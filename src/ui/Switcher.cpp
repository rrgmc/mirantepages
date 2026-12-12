// Adapted from mirante-core src/ui/QuickSwitcher.cpp.
#include "ui/Switcher.h"

#include "core/FuzzyMatch.h"
#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "kinds/ItemKind.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/SidebarDelegate.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPointer>
#include <QStringList>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

// The popup is a child of the window it shows over, so it moves with it and
// needs no window of its own. Focus stays in the line edit: the list never
// takes it, and the line edit forwards Up, Down, Page Up, Page Down, Enter and
// Escape. The popup hides when focus moves to a widget outside it.

namespace mirantepages {

namespace {

constexpr int kMaxRows = 200;          // rows listed at most
constexpr int kMaxVisibleRows = 10;
constexpr int kMaxWidth = 560;
constexpr int kMargin = 16;            // between the popup and the window's edges
constexpr int kTopRatio = 8;           // the popup's top is at 1 / kTopRatio of the window's height
constexpr int kRowPadding = 6;         // horizontal padding inside a row, and between its parts
constexpr int kVerticalPadding = 4;
constexpr int kIconSize = 16;
constexpr int kAddressPenalty = 32;    // a match on an item's address scores this much less
constexpr qreal kClosedOpacity = 0.5;  // a closed entry's row
constexpr qreal kSelectionRadius = 5.0;  // the selected row's fill, as in the sidebar

const QString separator = QStringLiteral(" › ");

enum Role {
    KindRole = Qt::UserRole + 1,
    DetailRole,
    PositionsRole,
    AddressRole,  // the address, for an entry matched by it; empty otherwise
    ClosedRole,
};

QString kindName(SwitcherEntry::Kind kind)
{
    switch (kind) {
    case SwitcherEntry::Kind::Task:
        return Switcher::tr("Task");
    case SwitcherEntry::Kind::TabGroup:
    case SwitcherEntry::Kind::FocusGroup:
        return Switcher::tr("Tab group");
    case SwitcherEntry::Kind::Item:
        return Switcher::tr("Item");
    }
    return QString();
}

// The order of kinds at equal scores: tasks, then tab groups and focus tab
// groups, then items.
int kindRank(SwitcherEntry::Kind kind)
{
    switch (kind) {
    case SwitcherEntry::Kind::Task:
        return 0;
    case SwitcherEntry::Kind::TabGroup:
    case SwitcherEntry::Kind::FocusGroup:
        return 1;
    case SwitcherEntry::Kind::Item:
        break;
    }
    return 2;
}

struct Ranked {
    SwitcherEntry entry;
    FuzzyMatch match;
    bool byAddress = false;
};

// The match of an entry: by its label, or by its address less the penalty,
// whichever scores higher. A match by the address has no positions in the
// label.
std::optional<Ranked> matchEntry(const SwitcherEntry &entry, const QString &query)
{
    std::optional<FuzzyMatch> label = fuzzyMatch(query, entry.label);
    std::optional<FuzzyMatch> address;
    if (entry.kind == SwitcherEntry::Kind::Item && !entry.address.isEmpty())
        address = fuzzyMatch(query, entry.address);
    if (address && (!label || address->score - kAddressPenalty > label->score)) {
        FuzzyMatch match;
        match.score = address->score - kAddressPenalty;
        return Ranked{entry, std::move(match), true};
    }
    if (label)
        return Ranked{entry, std::move(*label), false};
    return std::nullopt;
}

std::vector<Ranked> rankWithMatches(const std::vector<SwitcherEntry> &entries, const QString &query)
{
    std::vector<Ranked> ranked;
    for (const SwitcherEntry &entry : entries) {
        if (std::optional<Ranked> match = matchEntry(entry, query))
            ranked.push_back(std::move(*match));
    }
    if (query.isEmpty()) {
        // The sidebar's order, as candidates() gives it, with closed entries last.
        std::stable_partition(ranked.begin(), ranked.end(), [](const Ranked &r) { return !r.entry.closed; });
        return ranked;
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const Ranked &a, const Ranked &b) {
        if (a.match.score != b.match.score)
            return a.match.score > b.match.score;
        if (a.entry.closed != b.entry.closed)
            return !a.entry.closed;
        if (kindRank(a.entry.kind) != kindRank(b.entry.kind))
            return kindRank(a.entry.kind) < kindRank(b.entry.kind);
        const int byLabel = QString::compare(a.entry.label, b.entry.label, Qt::CaseInsensitive);
        if (byLabel != 0)
            return byLabel < 0;
        return QString::compare(a.entry.detail, b.entry.detail, Qt::CaseInsensitive) < 0;
    });
    return ranked;
}

// Paints a row: the icon, the kind as a small dimmed tag, the label with its
// matched characters in bold, the detail dimmed, and the address dimmed when
// the entry matched by it. A closed entry is dimmed as a whole. The selected
// row is filled with the active highlight and its text drawn in the
// highlighted text colour, as the sidebar's selected row: the style's own
// selection fill differs per platform, and the Windows 11 style's pale fill
// left that text unreadable.
class RowDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex & /*index*/) const override
    {
        return QSize(0, std::max(option.fontMetrics.height(), kIconSize) + 2 * kVerticalPadding);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        opt.text.clear();
        opt.icon = QIcon();
        opt.features &= ~QStyleOptionViewItem::HasDecoration;
        const bool selected = opt.state.testFlag(QStyle::State_Selected);
        const bool enabled = opt.state.testFlag(QStyle::State_Enabled);
        if (selected) {
            // The style draws neither the selection nor the hover under it.
            opt.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(opt.palette.color(QPalette::Active, QPalette::Highlight));
            painter->drawRoundedRect(QRectF(opt.rect).adjusted(1, 1, -1, -1), kSelectionRadius, kSelectionRadius);
            painter->restore();
        }
        const QWidget *widget = opt.widget;
        QStyle *style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        const QColor text = selected
            ? opt.palette.color(QPalette::Active, QPalette::HighlightedText)
            : opt.palette.color(enabled ? QPalette::Normal : QPalette::Disabled, QPalette::Text);
        QColor dim = text;
        dim.setAlphaF(0.6f);

        painter->save();
        if (index.data(ClosedRole).toBool())
            painter->setOpacity(kClosedOpacity);
        QRect rect = opt.rect.adjusted(kRowPadding, 0, -kRowPadding, 0);

        // The icon: a task's marker, a tab group's colour dot, or an item's
        // icon.
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull()) {
            const QIcon::Mode mode = selected && isColourDot(icon) ? QIcon::Selected : QIcon::Normal;
            const QRect iconRect(rect.left(), rect.top() + (rect.height() - kIconSize) / 2, kIconSize, kIconSize);
            icon.paint(painter, iconRect, Qt::AlignCenter, mode);
        }
        rect.setLeft(rect.left() + kIconSize + kRowPadding);

        // The kind tag, in a column wide enough for the widest kind name.
        QFont small = opt.font;
        small.setPointSizeF(small.pointSizeF() * 0.85);
        const QFontMetrics smallMetrics(small);
        int tagWidth = 0;
        for (SwitcherEntry::Kind kind :
             {SwitcherEntry::Kind::Task, SwitcherEntry::Kind::TabGroup, SwitcherEntry::Kind::Item})
            tagWidth = std::max(tagWidth, smallMetrics.horizontalAdvance(kindName(kind)));
        painter->setFont(small);
        painter->setPen(dim);
        painter->drawText(QRect(rect.left(), rect.top(), tagWidth, rect.height()), Qt::AlignLeft | Qt::AlignVCenter,
                          index.data(KindRole).toString());
        rect.setLeft(rect.left() + tagWidth + 2 * kRowPadding);

        // The label, in runs of matched and unmatched characters.
        const QString label = index.data(Qt::DisplayRole).toString();
        std::vector<bool> matched(static_cast<std::size_t>(label.size()), false);
        for (const QVariant &position : index.data(PositionsRole).toList()) {
            const int i = position.toInt();
            if (i >= 0 && i < label.size()) {
                matched[static_cast<std::size_t>(i)] = true;
                if (label.at(i).isHighSurrogate() && i + 1 < label.size())
                    matched[static_cast<std::size_t>(i) + 1] = true;
            }
        }
        QFont bold = opt.font;
        bold.setBold(true);
        int x = rect.left();
        const int labelRight = rect.right();
        painter->setPen(text);
        qsizetype start = 0;
        while (start < label.size()) {
            const bool on = matched[static_cast<std::size_t>(start)];
            qsizetype end = start + 1;
            while (end < label.size() && matched[static_cast<std::size_t>(end)] == on)
                ++end;
            const QString run = label.mid(start, end - start);
            const QFont &font = on ? bold : opt.font;
            const QFontMetrics metrics(font);
            const int width = metrics.horizontalAdvance(run);
            painter->setFont(font);
            if (x + width > labelRight) {
                const QString elided = metrics.elidedText(run, Qt::ElideRight, labelRight - x);
                painter->drawText(QRect(x, rect.top(), labelRight - x, rect.height()),
                                  Qt::AlignLeft | Qt::AlignVCenter, elided);
                x = labelRight;
                break;
            }
            painter->drawText(QRect(x, rect.top(), width, rect.height()), Qt::AlignLeft | Qt::AlignVCenter, run);
            x += width;
            start = end;
        }

        // The detail, then the address it matched by, cut on the right if
        // they do not fit.
        QString detail = index.data(DetailRole).toString();
        const QString address = index.data(AddressRole).toString();
        if (!address.isEmpty())
            detail = detail.isEmpty() ? address : detail + QStringLiteral("  ") + address;
        x += 2 * kRowPadding;
        if (!detail.isEmpty() && x < rect.right()) {
            painter->setFont(opt.font);
            painter->setPen(dim);
            const QRect detailRect(x, rect.top(), rect.right() - x, rect.height());
            painter->drawText(detailRect, Qt::AlignLeft | Qt::AlignVCenter,
                              opt.fontMetrics.elidedText(detail, Qt::ElideRight, detailRect.width()));
        }
        painter->restore();
    }
};

// Calls a function for each event of the objects it watches. The function
// returns true to stop the event.
class EventFilter : public QObject {
public:
    EventFilter(std::function<bool(QObject *, QEvent *)> filter, QObject *parent)
        : QObject(parent), m_filter(std::move(filter))
    {
    }

    bool eventFilter(QObject *watched, QEvent *event) override { return m_filter(watched, event); }

private:
    std::function<bool(QObject *, QEvent *)> m_filter;
};

} // namespace

struct Switcher::Private {
    Switcher *q = nullptr;
    const Model *model = nullptr;
    const KindRegistry *kinds = nullptr;
    const ItemIcons *itemIcons = nullptr;
    const GroupFilter *groupFilter = nullptr;
    QLineEdit *edit = nullptr;
    QListWidget *list = nullptr;
    QObject *filter = nullptr;
    QPointer<QWidget> watched;  // the window whose resizes place the popup
    std::vector<SwitcherEntry> candidates;
    std::vector<SwitcherEntry> shown;

    void watch(QWidget *window);
    QIcon iconOf(const SwitcherEntry &entry) const;
    void refilter();
    void moveSelection(int delta);
    void activateCurrent();
    void place();
    bool editKey(const QKeyEvent *event);
};

void Switcher::Private::watch(QWidget *window)
{
    if (watched == window)
        return;
    if (watched)
        watched->removeEventFilter(filter);
    watched = window;
    if (window)
        window->installEventFilter(filter);
}

QIcon Switcher::Private::iconOf(const SwitcherEntry &entry) const
{
    // As in the sidebar: a square in the task's colour, else the task marker.
    if (entry.kind == SwitcherEntry::Kind::Task) {
        const Task *task = model->task(entry.id);
        if (task && groupcolours::isValid(task->colour))
            return colourSquare(QColor(task->colour));
        return SidebarDelegate::taskMarker();
    }
    if (entry.kind == SwitcherEntry::Kind::TabGroup) {
        const TabGroup *tabGroup = model->tabGroup(entry.id);
        return tabGroup ? colourDot(tints::tabGroupColour(tabGroup->colour, q->palette())) : QIcon();
    }
    if (entry.kind == SwitcherEntry::Kind::FocusGroup) {
        const FocusGroup *group = model->focusGroup(entry.id);
        return group ? colourDot(tints::tabGroupColour(group->colour, q->palette())) : QIcon();
    }
    const Item *item = model->item(entry.id);
    if (!item)
        return QIcon();
    if (itemIcons)
        return itemIcons->icon(*item);
    const ItemKind *kind = kinds->find(item->kind);
    return kind ? lineIcon(kind->iconName()) : lineIcon(QStringLiteral("unknown"));
}

void Switcher::Private::refilter()
{
    list->clear();
    shown.clear();
    for (Ranked &ranked : rankWithMatches(candidates, edit->text())) {
        if (static_cast<int>(shown.size()) >= kMaxRows)
            break;
        auto *row = new QListWidgetItem(ranked.entry.label, list);
        row->setData(Qt::DecorationRole, iconOf(ranked.entry));
        row->setData(KindRole, kindName(ranked.entry.kind));
        row->setData(DetailRole, ranked.entry.detail);
        row->setData(AddressRole, ranked.byAddress ? ranked.entry.address : QString());
        row->setData(ClosedRole, ranked.entry.closed);
        QVariantList positions;
        for (int position : ranked.match.positions)
            positions.append(position);
        row->setData(PositionsRole, positions);
        shown.push_back(std::move(ranked.entry));
    }
    if (!shown.empty())
        list->setCurrentRow(0);
    place();
}

void Switcher::Private::moveSelection(int delta)
{
    const int count = list->count();
    if (count == 0)
        return;
    const int row = std::clamp(list->currentRow() + delta, 0, count - 1);
    list->setCurrentRow(row);
    list->scrollToItem(list->item(row));
}

void Switcher::Private::activateCurrent()
{
    const int row = list->currentRow();
    if (row < 0 || row >= static_cast<int>(shown.size()))
        return;
    const SwitcherEntry entry = shown[static_cast<std::size_t>(row)];
    q->hide();
    emit q->activated(entry);
}

// Centres the popup near the top of the window, over a list of at most
// kMaxVisibleRows rows. The list is hidden when nothing matches.
void Switcher::Private::place()
{
    const QWidget *parent = q->parentWidget();
    if (!parent)
        return;
    const int rows = std::min(list->count(), kMaxVisibleRows);
    list->setVisible(rows > 0);
    const int rowHeight = rows > 0 ? list->sizeHintForRow(0) : 0;
    list->setFixedHeight(rows * rowHeight + 2 * list->frameWidth());

    const int width = std::max(0, std::min(kMaxWidth, parent->width() - 2 * kMargin));
    const QMargins margins = q->layout()->contentsMargins();
    const int height =
        edit->sizeHint().height() + (rows > 0 ? list->height() : 0) + margins.top() + margins.bottom();
    q->setGeometry((parent->width() - width) / 2, parent->height() / kTopRatio, width, height);
}

bool Switcher::Private::editKey(const QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Down:
        moveSelection(1);
        return true;
    case Qt::Key_Up:
        moveSelection(-1);
        return true;
    case Qt::Key_PageDown:
        moveSelection(kMaxVisibleRows);
        return true;
    case Qt::Key_PageUp:
        moveSelection(-kMaxVisibleRows);
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        activateCurrent();
        return true;
    case Qt::Key_Escape:
        q->hide();
        return true;
    default:
        return false;
    }
}

Switcher::Switcher(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QFrame(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->model = &model;
    d->kinds = &kinds;

    setFrameShape(QFrame::StyledPanel);
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Base);

    d->edit = new QLineEdit(this);
    d->edit->setPlaceholderText(tr("Go to a task, a tab group or a page…"));
    d->edit->setFrame(false);

    d->list = new QListWidget(this);
    d->list->setFocusPolicy(Qt::NoFocus);
    d->list->setFrameShape(QFrame::NoFrame);
    d->list->setUniformItemSizes(true);
    d->list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    d->list->setItemDelegate(new RowDelegate(d->list));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    layout->addWidget(d->edit);
    layout->addWidget(d->list);

    d->filter = new EventFilter(
        [this](QObject *watched, QEvent *event) {
            if (watched == d->edit && event->type() == QEvent::KeyPress)
                return d->editKey(static_cast<QKeyEvent *>(event));
            if (watched == d->watched && event->type() == QEvent::Resize && isVisible())
                d->place();
            return false;
        },
        this);
    d->edit->installEventFilter(d->filter);
    d->watch(parent);

    connect(d->edit, &QLineEdit::textChanged, this, [this] { d->refilter(); });
    connect(d->list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        d->list->setCurrentItem(item);
        d->activateCurrent();
    });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget * /*old*/, QWidget *now) {
        if (isVisible() && now && now != this && !isAncestorOf(now))
            hide();
    });

    hide();
}

void Switcher::setItemIcons(const ItemIcons *icons) { d->itemIcons = icons; }
void Switcher::setGroupFilter(const GroupFilter *filter) { d->groupFilter = filter; }

Switcher::~Switcher()
{
    // The filter and the connections below read d. The children they watch
    // still receive events, such as focus changes, while QWidget's destructor
    // runs after d is gone, so remove them first. Deleting the filter takes
    // it off the window too.
    delete d->filter;
    disconnect(qApp, nullptr, this, nullptr);
    d->edit->disconnect(this);
    d->list->disconnect(this);
}

void Switcher::popup(QWidget *window)
{
    if (window && parentWidget() != window)
        setParent(window);
    d->watch(parentWidget());
    d->candidates = candidates(*d->model, *d->kinds, d->groupFilter);
    {
        const QSignalBlocker blocker(d->edit);
        d->edit->clear();
    }
    d->refilter();
    show();
    raise();
    d->edit->setFocus(Qt::PopupFocusReason);
}

std::vector<SwitcherEntry> Switcher::candidates(const Model &model, const KindRegistry &kinds, const GroupFilter *filter)
{
    std::vector<SwitcherEntry> entries;
    // The focus tab groups first, as the sidebar shows them at the top.
    for (const FocusGroup *focusGroup : model.focusGroups()) {
        if (!groupfilter::showsFocusGroup(filter, *focusGroup))
            continue;
        SwitcherEntry entry;
        entry.kind = SwitcherEntry::Kind::FocusGroup;
        entry.id = focusGroup->id;
        entry.label = focusGroup->name.isEmpty() ? tr("Untitled focus tab group") : focusGroup->name;
        entry.detail = tr("Focus");
        entries.push_back(std::move(entry));
    }
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        if (!groupfilter::showsGroup(filter, group->id))
            continue;
        // Nothing in the trash is offered: a project in the trash takes its
        // tasks with it. Done and archived tasks are, closed.
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                const bool closed = task->isClosed();
                SwitcherEntry taskEntry;
                taskEntry.kind = SwitcherEntry::Kind::Task;
                taskEntry.id = task->id;
                taskEntry.label = task->title;
                taskEntry.detail = group->name + separator + project->name;
                taskEntry.closed = closed;
                entries.push_back(std::move(taskEntry));

                for (const TabGroup &tabGroup : task->tabGroups) {
                    const QString name = displaynames::tabGroupName(tabGroup);
                    SwitcherEntry entry;
                    entry.kind = SwitcherEntry::Kind::TabGroup;
                    entry.id = tabGroup.id;
                    entry.tabGroupId = tabGroup.id;
                    entry.label = name;
                    entry.detail = group->name + separator + project->name + separator + task->title;
                    entry.closed = closed;
                    entries.push_back(std::move(entry));

                    const QString itemDetail = project->name + separator + task->title + separator + name;
                    for (const Item &item : tabGroup.items) {
                        const ItemKind *kind = kinds.find(item.kind);
                        SwitcherEntry itemEntry;
                        itemEntry.kind = SwitcherEntry::Kind::Item;
                        itemEntry.id = item.id;
                        itemEntry.tabGroupId = tabGroup.id;
                        itemEntry.label = displaynames::itemTitle(item, kind);
                        itemEntry.address = kind ? kind->address(item.config) : QString();
                        itemEntry.detail = itemDetail;
                        itemEntry.closed = closed;
                        entries.push_back(std::move(itemEntry));
                    }
                }
            }
        }
    }
    return entries;
}

std::vector<SwitcherEntry> Switcher::rank(const std::vector<SwitcherEntry> &entries, const QString &query)
{
    std::vector<SwitcherEntry> result;
    for (Ranked &ranked : rankWithMatches(entries, query))
        result.push_back(std::move(ranked.entry));
    return result;
}

QStringList Switcher::shownLabels() const
{
    QStringList labels;
    for (const SwitcherEntry &entry : d->shown)
        labels.append(entry.label);
    return labels;
}

void Switcher::setQuery(const QString &query) { d->edit->setText(query); }

void Switcher::activateRow(int row)
{
    if (row < 0 || row >= d->list->count())
        return;
    d->list->setCurrentRow(row);
    d->activateCurrent();
}

} // namespace mirantepages
