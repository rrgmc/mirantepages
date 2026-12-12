#include "ui/DestinationPicker.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFont>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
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

    QLineEdit *search = nullptr;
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
        return item;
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
            QString searchText = task->title + QLatin1Char('\n') + name;
            if (const Project *project = model->project(task->projectId)) {
                searchText += QLatin1Char('\n') + project->name;
                if (const Group *group = model->group(project->groupId))
                    searchText += QLatin1Char('\n') + group->name;
            }
            QTreeWidgetItem *item =
                row(section, DestinationPicker::tr("%1 › %2").arg(task->title, name), Destination, id, searchText);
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
    d->tree->setColumnCount(1);
    d->tree->setSelectionMode(QAbstractItemView::SingleSelection);
    d->tree->setUniformRowHeights(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    d->ok = buttons->button(QDialogButtonBox::Ok);
    d->ok->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (!d->chosenId().isEmpty())
            accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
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
