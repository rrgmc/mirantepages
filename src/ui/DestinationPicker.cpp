#include "ui/DestinationPicker.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/SamePage.h"
#include "core/Sorting.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QFont>
#include <QHeaderView>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

enum Role {
    IdRole = Qt::UserRole,
    KindRole,     // a RowKind
    SearchRole,   // the names of the row and its parents, for filtering
};

enum RowKind {
    Heading,       // a group, project, the "Recent" section, or a task in TabGroup mode
    Destination,   // a tab group, or a task in Task mode
    NewTabGroup,   // "New tab group in this task…"; its id is the task's
};

RowKind kindOf(const QTreeWidgetItem *row)
{
    return RowKind(row->data(0, KindRole).toInt());
}

bool isDestination(const QTreeWidgetItem *row)
{
    return row && kindOf(row) != Heading;
}

// Sends the arrow keys and Page Up and Down from the search field to the
// tree, so the user can type and then move to a row without leaving it.
class KeyForwarder : public QObject
{
public:
    KeyForwarder(QObject *parent, QWidget *target) : QObject(parent), m_target(target) {}

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            switch (key->key()) {
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown: {
                QKeyEvent copy(key->type(), key->key(), key->modifiers(), key->text());
                QCoreApplication::sendEvent(m_target, &copy);
                return true;
            }
            default:
                break;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QWidget *m_target;
};

// Calls back on a left click released over the watched widget.
class ClickWatcher : public QObject
{
public:
    ClickWatcher(QObject *parent, std::function<void()> clicked) : QObject(parent), m_clicked(std::move(clicked)) {}

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            auto *widget = qobject_cast<QWidget *>(watched);
            if (mouse->button() == Qt::LeftButton && widget && widget->rect().contains(mouse->position().toPoint())) {
                m_clicked();
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void()> m_clicked;
};

} // namespace

struct DestinationPicker::Private
{
    DestinationPicker *q = nullptr;
    const Model *model = nullptr;
    Mode mode = Mode::TabGroup;
    QStringList recent;
    QString excluded;
    bool offersInbox = false;
    const GroupFilter *filter = nullptr;
    QList<QUrl> pages;
    QHash<QString, int> held;   // how many of the pages each tab group, or kInboxId, holds
    int pageCount = 0;          // the pages, each once
    samepage::Place firstPlace; // the first place that holds a page; the note names it
    samepage::Place shownSaved; // set when a click on the note closed the picker

    QLineEdit *search = nullptr;
    QFrame *noteBar = nullptr;   // the note and its Show button, on amber
    QLabel *note = nullptr;
    QTreeWidget *tree = nullptr;
    QPushButton *ok = nullptr;
    QObject *keyForwarder = nullptr;

    QTreeWidgetItem *row(QTreeWidgetItem *parent, const QString &text, RowKind kind, const QString &id,
                         const QString &searchText)
    {
        auto *item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
        item->setText(0, text);
        item->setData(0, IdRole, id);
        item->setData(0, KindRole, int(kind));
        item->setData(0, SearchRole, searchText.toCaseFolded());
        if (kind == Heading)
            item->setFlags(Qt::ItemIsEnabled);
        if (kind == Destination) {
            item->setText(1, heldText(id));
            item->setForeground(1, q->palette().brush(QPalette::Disabled, QPalette::Text));
        }
        return item;
    }

    QString heldText(const QString &id) const
    {
        const int count = held.value(id);
        if (count == 0)
            return {};
        return count == pageCount ? DestinationPicker::tr("Already here")
                                  : DestinationPicker::tr("%1 of %2 here").arg(count).arg(pageCount);
    }

    QString placeName(const samepage::Place &place) const
    {
        if (place.isInbox())
            return DestinationPicker::tr("the Inbox");
        const TabGroup *tabGroup = model->tabGroup(place.tabGroupId);
        return tabGroup ? displaynames::tabGroupName(*tabGroup) : QString();
    }

    // The tab group's name with its path, "Logs (Work › backend › SW-1234)".
    QString placeText(const samepage::Place &place) const
    {
        if (place.isInbox())
            return placeName(place);
        QStringList path;
        if (const Task *task = model->taskOfTabGroup(place.tabGroupId)) {
            if (const Project *project = model->project(task->projectId)) {
                if (const Group *group = model->group(project->groupId))
                    path << group->name;
                path << project->name;
            }
            path << task->title;
        }
        return DestinationPicker::tr("%1 (%2)").arg(placeName(place), path.join(QStringLiteral(" › ")));
    }

    static QString others(int count)
    {
        return count == 1 ? DestinationPicker::tr("1 other place") : DestinationPicker::tr("%1 other places").arg(count);
    }

    // Finds where the pages are saved, fills held, and words the note, as
    // the extension's savedNote() does.
    void findSaved()
    {
        held.clear();
        pageCount = 0;
        firstPlace = {};
        int savedCount = 0;
        std::vector<samepage::Place> places;   // each place once, in the order found
        QSet<QString> seenPages;
        QSet<QString> seenPlaces;
        for (const QUrl &url : std::as_const(pages)) {
            const QString key = samepage::key(url);
            const QString page = key.isEmpty() ? url.toString() : key;
            if (seenPages.contains(page))
                continue;
            seenPages.insert(page);
            ++pageCount;
            const std::vector<samepage::Place> found = samepage::places(*model, url, filter);
            if (found.empty())
                continue;
            ++savedCount;
            for (const samepage::Place &place : found) {
                const QString id = place.isInbox() ? kInboxId : place.tabGroupId;
                ++held[id];
                if (!seenPlaces.contains(id)) {
                    seenPlaces.insert(id);
                    places.push_back(place);
                }
            }
        }

        QString text;
        if (savedCount > 0) {
            firstPlace = places[0];
            const int rest = int(places.size()) - 1;
            if (pageCount == 1) {
                text = rest == 0 ? DestinationPicker::tr("Already in %1.").arg(placeText(places[0]))
                                 : DestinationPicker::tr("Already in %1 and %2.").arg(placeText(places[0]), others(rest));
            } else {
                const QString count =
                    savedCount == pageCount
                        ? DestinationPicker::tr("All %1 pages are already saved").arg(pageCount)
                        : DestinationPicker::tr("%1 of %2 pages are already saved").arg(savedCount).arg(pageCount);
                if (places.size() == 1)
                    text = DestinationPicker::tr("%1, in %2.").arg(count, placeName(places[0]));
                else if (places.size() == 2)
                    text = DestinationPicker::tr("%1, in %2 and %3.").arg(count, placeName(places[0]), placeName(places[1]));
                else
                    text = DestinationPicker::tr("%1, in %2 and %3.").arg(count, placeName(places[0]), others(rest));
            }
        }
        note->setText(text);
        noteBar->setVisible(!text.isEmpty());
    }

    void showSaved()
    {
        if (noteBar->isHidden() || firstPlace.itemId.isEmpty())
            return;
        shownSaved = firstPlace;
        q->reject();
    }

    QIcon tabGroupIcon(const TabGroup &tabGroup) const
    {
        return colourDot(tints::tabGroupColour(tabGroup.colour, q->palette()));
    }

    // A task that can take a tab group: known, active, and not in the trash.
    bool isActiveTask(const Task *task) const
    {
        return task && !task->isClosed() && !model->taskInTrash(task->id);
    }

    void addRecent()
    {
        QTreeWidgetItem *section = nullptr;
        QSet<QString> seen;
        for (const QString &id : std::as_const(recent)) {
            if (id == excluded || seen.contains(id))
                continue;
            seen.insert(id);
            const TabGroup *tabGroup = model->tabGroup(id);
            const Task *task = model->taskOfTabGroup(id);
            if (!tabGroup || !isActiveTask(task) || !groupfilter::showsTabGroup(filter, id))
                continue;
            if (!section) {
                section = row(nullptr, DestinationPicker::tr("Recent"), Heading, QString(), QString());
                QFont font = section->font(0);
                font.setBold(true);
                section->setFont(0, font);
            }
            const QString name = displaynames::tabGroupName(*tabGroup);
            QString text = task->title + QStringLiteral(" › ") + name;
            QString searchText = task->title + QLatin1Char('\n') + name;
            if (const Project *project = model->project(task->projectId)) {
                text.prepend(project->name + QStringLiteral(" › "));
                searchText += QLatin1Char('\n') + project->name;
                if (const Group *group = model->group(project->groupId))
                    searchText += QLatin1Char('\n') + group->name;
            }
            QTreeWidgetItem *item = row(section, text, Destination, id, searchText);
            item->setIcon(0, tabGroupIcon(*tabGroup));
        }
    }

    void addTree()
    {
        for (const Group *group : sorting::sortedGroups(model->groups())) {
            if (!groupfilter::showsGroup(filter, group->id))
                continue;
            QTreeWidgetItem *groupRow = row(nullptr, group->name, Heading, group->id, group->name);
            QFont font = groupRow->font(0);
            font.setBold(true);
            groupRow->setFont(0, font);
            for (const Project *project : sorting::sortedProjects(model->projectsOfGroup(group->id))) {
                const QString projectPath = group->name + QLatin1Char('\n') + project->name;
                QTreeWidgetItem *projectRow = row(groupRow, project->name, Heading, project->id, projectPath);
                for (const Task *task : sorting::sortedTasks(model->tasksOfProject(project->id), false)) {
                    if (!isActiveTask(task))
                        continue;
                    const QString taskPath = projectPath + QLatin1Char('\n') + task->title;
                    if (mode == Mode::Task) {
                        if (task->id != excluded)
                            row(projectRow, task->title, Destination, task->id, taskPath);
                        continue;
                    }
                    QTreeWidgetItem *taskRow = row(projectRow, task->title, Heading, task->id, taskPath);
                    for (const TabGroup &tabGroup : task->tabGroups) {
                        if (tabGroup.id == excluded)
                            continue;
                        const QString name = displaynames::tabGroupName(tabGroup);
                        QTreeWidgetItem *item =
                            row(taskRow, name, Destination, tabGroup.id, taskPath + QLatin1Char('\n') + name);
                        item->setIcon(0, tabGroupIcon(tabGroup));
                    }
                    QTreeWidgetItem *add = row(taskRow, DestinationPicker::tr("New tab group in this task…"),
                                               NewTabGroup, task->id, taskPath);
                    QFont italic = add->font(0);
                    italic.setItalic(true);
                    add->setFont(0, italic);
                }
                if (projectRow->childCount() == 0)
                    delete projectRow;
            }
            if (groupRow->childCount() == 0)
                delete groupRow;
        }
    }

    void rebuild()
    {
        const QString currentId = chosenId();
        const bool currentNew = wantsNewTabGroup();
        findSaved();
        tree->clear();
        if (mode == Mode::TabGroup && offersInbox) {
            QTreeWidgetItem *inbox =
                row(nullptr, DestinationPicker::tr("Inbox"), Destination, kInboxId, DestinationPicker::tr("Inbox"));
            QFont font = inbox->font(0);
            font.setBold(true);
            inbox->setFont(0, font);
        }
        if (mode == Mode::TabGroup)
            addRecent();
        addTree();
        tree->expandAll();
        applyFilter();
        if (!currentId.isEmpty())
            choose(currentId, currentNew);
        if (!isDestination(tree->currentItem()))
            chooseFirst();
        updateOk();
    }

    // Shows the rows that match each word of the filter, with their parents.
    // Returns whether the row, or one of its children, is shown.
    bool filterRow(QTreeWidgetItem *item, const QStringList &words)
    {
        bool childShown = false;
        for (int i = 0; i < item->childCount(); ++i)
            childShown = filterRow(item->child(i), words) || childShown;
        bool matches = false;
        if (kindOf(item) != Heading || item->childCount() == 0) {
            const QString text = item->data(0, SearchRole).toString();
            matches = true;
            for (const QString &word : words) {
                if (!text.contains(word)) {
                    matches = false;
                    break;
                }
            }
        }
        const bool shown = matches || childShown;
        item->setHidden(!shown);
        return shown;
    }

    void applyFilter()
    {
        const QStringList words = search->text().toCaseFolded().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
            filterRow(tree->topLevelItem(i), words);
        if (QTreeWidgetItem *current = tree->currentItem(); !current || current->isHidden() || !isDestination(current))
            chooseFirst();
        updateOk();
    }

    // The visible destination rows, in order.
    std::vector<QTreeWidgetItem *> shownRows() const
    {
        std::vector<QTreeWidgetItem *> rows;
        for (QTreeWidgetItemIterator it(tree, QTreeWidgetItemIterator::NotHidden); *it; ++it) {
            if (isDestination(*it))
                rows.push_back(*it);
        }
        return rows;
    }

    void chooseFirst()
    {
        const std::vector<QTreeWidgetItem *> rows = shownRows();
        tree->setCurrentItem(rows.empty() ? nullptr : rows.front());
    }

    void choose(const QString &id, bool newTabGroup)
    {
        for (QTreeWidgetItem *item : shownRows()) {
            if (item->data(0, IdRole).toString() == id && (kindOf(item) == NewTabGroup) == newTabGroup) {
                tree->setCurrentItem(item);
                tree->scrollToItem(item);
                return;
            }
        }
    }

    QString chosenId() const
    {
        QTreeWidgetItem *current = tree->currentItem();
        return isDestination(current) && !current->isHidden() ? current->data(0, IdRole).toString() : QString();
    }

    bool wantsNewTabGroup() const
    {
        QTreeWidgetItem *current = tree->currentItem();
        return current && !current->isHidden() && kindOf(current) == NewTabGroup;
    }

    void updateOk() { ok->setEnabled(!chosenId().isEmpty()); }

    // A heading made current, by the arrow keys or a click, passes the
    // current row on to the nearest destination in the direction of travel,
    // or back to the previous row if there is none that way.
    bool skipping = false;
    void skipHeading(QTreeWidgetItem *current, QTreeWidgetItem *previous)
    {
        if (skipping || !current || isDestination(current))
            return;
        std::vector<QTreeWidgetItem *> rows;
        for (QTreeWidgetItemIterator it(tree, QTreeWidgetItemIterator::NotHidden); *it; ++it)
            rows.push_back(*it);
        const auto position = [&](QTreeWidgetItem *item) {
            return int(std::find(rows.begin(), rows.end(), item) - rows.begin());
        };
        const int at = position(current);
        const bool down = !previous || position(previous) < at;
        QTreeWidgetItem *target = nullptr;
        for (int i = at; i >= 0 && i < int(rows.size()) && !target; i += down ? 1 : -1) {
            if (isDestination(rows[size_t(i)]))
                target = rows[size_t(i)];
        }
        if (!target)
            target = isDestination(previous) ? previous : nullptr;
        skipping = true;
        tree->setCurrentItem(target);
        skipping = false;
    }
};

DestinationPicker::DestinationPicker(const Model &model, Mode mode, const QStringList &recentTabGroupIds,
                                     QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->q = this;
    d->model = &model;
    d->mode = mode;
    if (mode == Mode::TabGroup)
        d->recent = recentTabGroupIds;

    setWindowTitle(mode == Mode::Task ? tr("Move to Task") : tr("Move to"));
    resize(420, 480);

    d->search = new QLineEdit(this);
    d->search->setObjectName(QStringLiteral("search"));
    d->search->setPlaceholderText(mode == Mode::Task ? tr("Search groups, projects and tasks")
                                                     : tr("Search groups, projects, tasks and tab groups"));
    d->search->setClearButtonEnabled(true);

    d->tree = new QTreeWidget(this);
    d->tree->setObjectName(QStringLiteral("destinations"));
    d->tree->setHeaderHidden(true);
    // The second column says which rows hold the pages already.
    d->tree->setColumnCount(2);
    d->tree->header()->setStretchLastSection(false);
    d->tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    d->tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    d->tree->setSelectionMode(QAbstractItemView::SingleSelection);
    d->tree->setUniformRowHeights(true);

    // Dark text on amber, as the main window's warning bar, so the note is
    // noticed. A click anywhere on it shows the first place.
    d->noteBar = new QFrame(this);
    d->noteBar->setObjectName(QStringLiteral("savedBar"));
    d->noteBar->setFrameShape(QFrame::NoFrame);
    d->noteBar->setAutoFillBackground(true);
    QPalette notePalette = d->noteBar->palette();
    notePalette.setColor(QPalette::Window, tints::problemFill());
    notePalette.setColor(QPalette::WindowText, tints::problemText());
    notePalette.setColor(QPalette::ButtonText, tints::problemText());
    d->noteBar->setPalette(notePalette);
    d->noteBar->setCursor(Qt::PointingHandCursor);
    d->noteBar->setToolTip(tr("Show where it is saved"));
    // The pages' names come from the synced workspace files: plain text only.
    d->note = new QLabel(d->noteBar);
    d->note->setObjectName(QStringLiteral("savedNote"));
    d->note->setWordWrap(true);
    d->note->setTextFormat(Qt::PlainText);
    QFont noteFont = d->note->font();
    noteFont.setBold(true);
    d->note->setFont(noteFont);
    auto *show = new QToolButton(d->noteBar);
    show->setObjectName(QStringLiteral("showSaved"));
    show->setText(tr("Show"));
    show->setAutoRaise(true);
    show->setFocusPolicy(Qt::NoFocus);
    auto *noteLayout = new QHBoxLayout(d->noteBar);
    noteLayout->setContentsMargins(8, 6, 4, 6);
    noteLayout->addWidget(d->note, 1);
    noteLayout->addWidget(show);
    connect(show, &QToolButton::clicked, this, [this] { d->showSaved(); });
    d->noteBar->installEventFilter(new ClickWatcher(this, [this] { d->showSaved(); }));
    d->noteBar->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    d->ok = buttons->button(QDialogButtonBox::Ok);
    d->ok->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (!d->chosenId().isEmpty())
            accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(d->noteBar);
    layout->addWidget(d->search);
    layout->addWidget(d->tree, 1);
    layout->addWidget(buttons);

    connect(d->search, &QLineEdit::textChanged, this, [this] { d->applyFilter(); });
    connect(d->tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem *current, QTreeWidgetItem *previous) {
                d->skipHeading(current, previous);
                d->updateOk();
            });
    connect(d->tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        if (isDestination(item)) {
            d->tree->setCurrentItem(item);
            accept();
        }
    });
    d->keyForwarder = new KeyForwarder(this, d->tree);
    d->search->installEventFilter(d->keyForwarder);

    d->rebuild();
    d->search->setFocus();
}

DestinationPicker::~DestinationPicker()
{
    // The search field and the tree outlive d, so their signals must not reach it.
    d->search->removeEventFilter(d->keyForwarder);
    d->search->disconnect(this);
    d->tree->disconnect(this);
}

QString DestinationPicker::chosenId() const { return d->chosenId(); }
bool DestinationPicker::wantsNewTabGroup() const { return d->wantsNewTabGroup(); }

void DestinationPicker::setExcluded(const QString &id)
{
    d->excluded = id;
    d->rebuild();
}

void DestinationPicker::setOffersInbox(bool offers)
{
    if (d->mode != Mode::TabGroup || offers == d->offersInbox)
        return;
    d->offersInbox = offers;
    d->rebuild();
    if (offers)
        d->choose(kInboxId, false);
}

void DestinationPicker::setGroupFilter(const GroupFilter *filter)
{
    d->filter = filter;
    d->rebuild();
}

void DestinationPicker::setPages(const QList<QUrl> &urls)
{
    d->pages = urls;
    d->rebuild();
}

QString DestinationPicker::savedNote() const { return d->noteBar->isHidden() ? QString() : d->note->text(); }

samepage::Place DestinationPicker::shownPlace() const { return d->shownSaved; }

void DestinationPicker::showSaved() { d->showSaved(); }

QString DestinationPicker::heldText(const QString &id) const { return d->heldText(id); }

void DestinationPicker::setFilter(const QString &text) { d->search->setText(text); }

void DestinationPicker::choose(const QString &id, bool newTabGroup) { d->choose(id, newTabGroup); }

QStringList DestinationPicker::shownIds() const
{
    QStringList ids;
    for (const QTreeWidgetItem *item : d->shownRows())
        ids << item->data(0, IdRole).toString();
    return ids;
}

} // namespace mirantepages
