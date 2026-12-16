#include "ui/DuplicatesDialog.h"

#include "core/Duplicates.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

enum Column { TitleColumn, WhereColumn, AddressColumn, ColumnCount };
enum Role { ItemIdRole = Qt::UserRole, TabGroupIdRole, EntryIdRole };

QString itemIdOf(const QTreeWidgetItem *row) { return row->data(TitleColumn, ItemIdRole).toString(); }

bool isCopy(const QTreeWidgetItem *row) { return row && row->parent(); }

} // namespace

struct DuplicatesDialog::Private {
    Private(DuplicatesDialog *q, const Model &model, const KindRegistry &kinds, EntityActions &actions)
        : q(q), model(model), kinds(kinds), actions(actions)
    {
    }

    DuplicatesDialog *q;
    const Model &model;
    const KindRegistry &kinds;
    EntityActions &actions;
    const ItemIcons *icons = nullptr;
    const GroupFilter *filter = nullptr;
    QTreeWidget *list = nullptr;
    QLabel *empty = nullptr;
    QPushButton *goToButton = nullptr;
    QPushButton *keepButton = nullptr;
    QPushButton *removeButton = nullptr;

    QIcon iconOf(const Item &item) const
    {
        if (icons)
            return icons->icon(item);
        const ItemKind *kind = kinds.find(item.kind);
        return lineIcon(kind ? kind->iconName() : QStringLiteral("unknown"));
    }

    // Where a copy is, and whether its task is done or archived.
    QString whereOf(const duplicates::Copy &copy, bool *closed) const
    {
        *closed = false;
        if (copy.isInbox())
            return DuplicatesDialog::tr("Inbox");
        const TabGroup *tabGroup = model.tabGroup(copy.tabGroupId);
        const Task *task = model.taskOfTabGroup(copy.tabGroupId);
        const Project *project = task ? model.project(task->projectId) : nullptr;
        const Group *group = project ? model.group(project->groupId) : nullptr;
        if (!tabGroup || !task || !project || !group)
            return {};
        *closed = task->isClosed();
        return QStringList{group->name, project->name, task->title, displaynames::tabGroupName(*tabGroup)}
            .join(DuplicatesDialog::tr(" › "));
    }

    const Item *itemOf(const duplicates::Copy &copy) const
    {
        if (copy.isInbox()) {
            const InboxEntry *entry = model.inboxEntry(copy.entryId);
            return entry ? &entry->item : nullptr;
        }
        return model.item(copy.itemId);
    }

    // The list is made again on every change, keeping the current row and
    // the selection of the copies still listed.
    void fill()
    {
        const QStringList selected = q->selectedIds();
        const QTreeWidgetItem *currentRow = list->currentItem();
        const QString current = isCopy(currentRow) ? itemIdOf(currentRow) : QString();
        const QColor dimmed = q->palette().color(QPalette::Disabled, QPalette::Text);
        const std::vector<duplicates::Set> sets = duplicates::find(model, filter);
        {
            const QSignalBlocker blocker(list);
            list->clear();
            for (const duplicates::Set &set : sets) {
                auto *setRow = new QTreeWidgetItem(list);
                setRow->setFlags(Qt::ItemIsEnabled);
                QString firstTitle;
                for (const duplicates::Copy &copy : set.copies) {
                    const Item *item = itemOf(copy);
                    if (!item)
                        continue;
                    const ItemKind *kind = kinds.find(item->kind);
                    const QString title = displaynames::itemTitle(*item, kind);
                    if (firstTitle.isEmpty()) {
                        firstTitle = title;
                        setRow->setIcon(TitleColumn, iconOf(*item));
                    }
                    bool closed = false;
                    const QString where = whereOf(copy, &closed);
                    const QString address = kind ? kind->address(item->config) : QString();
                    auto *row = new QTreeWidgetItem(setRow);
                    row->setData(TitleColumn, ItemIdRole, copy.itemId);
                    row->setData(TitleColumn, TabGroupIdRole, copy.tabGroupId);
                    row->setData(TitleColumn, EntryIdRole, copy.entryId);
                    row->setIcon(TitleColumn, iconOf(*item));
                    row->setText(TitleColumn, title);
                    row->setToolTip(TitleColumn, title);
                    row->setText(WhereColumn, where);
                    row->setToolTip(WhereColumn, where);
                    row->setText(AddressColumn, address);
                    row->setToolTip(AddressColumn, address);
                    if (closed) {
                        for (int column = 0; column < ColumnCount; ++column)
                            row->setForeground(column, dimmed);
                    }
                    if (copy.itemId == current)
                        list->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
                }
                setRow->setText(TitleColumn, DuplicatesDialog::tr("%1 (%2 copies)")
                                                 .arg(firstTitle)
                                                 .arg(setRow->childCount()));
                setRow->setFirstColumnSpanned(true);
            }
            list->expandAll();
            q->select(selected);
        }
        empty->setVisible(sets.empty());
        list->setVisible(!sets.empty());
        updateButtons();
    }

    void updateButtons()
    {
        const int count = static_cast<int>(q->selectedIds().size());
        goToButton->setEnabled(count == 1);
        keepButton->setEnabled(count == 1);
        removeButton->setEnabled(count > 0);
    }

    QTreeWidgetItem *find(const QString &itemId) const
    {
        for (QTreeWidgetItemIterator it(list); *it; ++it) {
            if (isCopy(*it) && itemIdOf(*it) == itemId)
                return *it;
        }
        return nullptr;
    }

    void open(const QTreeWidgetItem *row)
    {
        if (!isCopy(row))
            return;
        const QString entryId = row->data(TitleColumn, EntryIdRole).toString();
        if (!entryId.isEmpty())
            emit q->openInboxRequested(entryId);
        else
            emit q->openRequested(row->data(TitleColumn, TabGroupIdRole).toString(), itemIdOf(row));
    }

    // Removes the copies of rows, items and entries together.
    void remove(const QList<const QTreeWidgetItem *> &rows)
    {
        QStringList itemIds;
        QStringList entryIds;
        for (const QTreeWidgetItem *row : rows) {
            const QString entryId = row->data(TitleColumn, EntryIdRole).toString();
            if (entryId.isEmpty())
                itemIds << itemIdOf(row);
            else
                entryIds << entryId;
        }
        if (!itemIds.isEmpty() || !entryIds.isEmpty())
            actions.removeCopies(itemIds, entryIds);
    }
};

DuplicatesDialog::DuplicatesDialog(const Model &model, const KindRegistry &kinds, EntityActions &actions,
                                   QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>(this, model, kinds, actions))
{
    setWindowTitle(tr("Duplicate Pages"));
    setObjectName(QStringLiteral("duplicatesDialog"));
    setModal(false);
    resize(860, 480);

    auto *intro = new QLabel(tr("Pages saved more than once, in tab groups and the Inbox."), this);
    intro->setWordWrap(true);

    d->empty = new QLabel(tr("No duplicate pages."), this);
    d->empty->setObjectName(QStringLiteral("duplicatesEmpty"));
    d->empty->setAlignment(Qt::AlignCenter);

    d->list = new QTreeWidget(this);
    d->list->setObjectName(QStringLiteral("duplicatesList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Title"), tr("Where"), tr("Address")});
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setItemsExpandable(false);
    d->list->header()->setStretchLastSection(false);
    for (int column = 0; column < ColumnCount; ++column)
        d->list->header()->setSectionResizeMode(column, QHeaderView::Stretch);

    // A double-click, or Enter, shows the copy.
    connect(d->list, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *row) { d->open(row); });
    connect(d->list, &QTreeWidget::itemSelectionChanged, this, [this] { d->updateButtons(); });

    // Delete, and Backspace on macOS, removes the selected copies.
    QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
    if (platform::backspaceDeletes())
        removeKeys.append(QKeySequence(Qt::Key_Backspace));
    auto *removeAction = new QAction(tr("Remove"), this);
    removeAction->setObjectName(QStringLiteral("duplicatesRemoveAction"));
    removeAction->setShortcuts(removeKeys);
    removeAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(removeAction, &QAction::triggered, this, [this] { removeSelected(); });
    d->list->addAction(removeAction);

    // No button is the default, so Enter in the list shows the copy.
    const auto addButton = [this](const QString &text, const char *name) {
        auto *button = new QPushButton(text, this);
        button->setObjectName(QString::fromLatin1(name));
        button->setAutoDefault(false);
        return button;
    };
    d->goToButton = addButton(tr("Go To"), "duplicatesGoTo");
    connect(d->goToButton, &QPushButton::clicked, this, [this] {
        const QStringList ids = selectedIds();
        if (ids.size() == 1)
            goTo(ids.first());
    });
    d->keepButton = addButton(tr("Keep Only This"), "duplicatesKeep");
    d->keepButton->setToolTip(tr("Remove the other copies of this page"));
    connect(d->keepButton, &QPushButton::clicked, this, [this] {
        const QStringList ids = selectedIds();
        if (ids.size() == 1)
            keepOnly(ids.first());
    });
    d->removeButton = addButton(tr("Remove"), "duplicatesRemove");
    connect(d->removeButton, &QPushButton::clicked, this, [this] { removeSelected(); });
    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    close->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(d->goToButton);
    buttons->addWidget(d->keepButton);
    buttons->addWidget(d->removeButton);
    buttons->addStretch(1);
    buttons->addWidget(close);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addWidget(d->empty, 1);
    layout->addWidget(d->list, 1);
    layout->addLayout(buttons);

    const auto refill = [this] { d->fill(); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::groupAdded, this, refill);
    connect(&model, &Model::groupChanged, this, refill);
    connect(&model, &Model::groupRemoved, this, refill);
    connect(&model, &Model::projectAdded, this, refill);
    connect(&model, &Model::projectChanged, this, refill);
    connect(&model, &Model::projectRemoved, this, refill);
    connect(&model, &Model::taskAdded, this, refill);
    connect(&model, &Model::taskChanged, this, refill);
    connect(&model, &Model::taskRemoved, this, refill);
    connect(&model, &Model::inboxEntryAdded, this, refill);
    connect(&model, &Model::inboxEntryChanged, this, refill);
    connect(&model, &Model::inboxEntryRemoved, this, refill);
    d->fill();
}

DuplicatesDialog::~DuplicatesDialog() = default;

void DuplicatesDialog::setItemIcons(const ItemIcons *icons)
{
    if (d->icons)
        disconnect(d->icons, nullptr, this, nullptr);
    d->icons = icons;
    if (icons)
        connect(icons, &ItemIcons::changed, this, [this] { d->fill(); });
    d->fill();
}

void DuplicatesDialog::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter)
        connect(filter, &GroupFilter::changed, this, [this] { d->fill(); });
    d->fill();
}

QList<QStringList> DuplicatesDialog::shownSets() const
{
    QList<QStringList> sets;
    for (int i = 0; i < d->list->topLevelItemCount(); ++i) {
        const QTreeWidgetItem *setRow = d->list->topLevelItem(i);
        QStringList ids;
        for (int j = 0; j < setRow->childCount(); ++j)
            ids << itemIdOf(setRow->child(j));
        sets << ids;
    }
    return sets;
}

QStringList DuplicatesDialog::selectedIds() const
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(d->list, QTreeWidgetItemIterator::Selected); *it; ++it) {
        if (isCopy(*it))
            ids << itemIdOf(*it);
    }
    return ids;
}

void DuplicatesDialog::select(const QStringList &itemIds)
{
    const QSet<QString> wanted(itemIds.begin(), itemIds.end());
    for (QTreeWidgetItemIterator it(d->list); *it; ++it) {
        if (isCopy(*it))
            (*it)->setSelected(wanted.contains(itemIdOf(*it)));
    }
}

void DuplicatesDialog::goTo(const QString &itemId) { d->open(d->find(itemId)); }

void DuplicatesDialog::removeSelected()
{
    QList<const QTreeWidgetItem *> rows;
    for (QTreeWidgetItemIterator it(d->list, QTreeWidgetItemIterator::Selected); *it; ++it) {
        if (isCopy(*it))
            rows << *it;
    }
    d->remove(rows);
}

void DuplicatesDialog::keepOnly(const QString &itemId)
{
    const QTreeWidgetItem *kept = d->find(itemId);
    if (!kept)
        return;
    QList<const QTreeWidgetItem *> rows;
    const QTreeWidgetItem *setRow = kept->parent();
    for (int i = 0; i < setRow->childCount(); ++i) {
        if (setRow->child(i) != kept)
            rows << setRow->child(i);
    }
    d->remove(rows);
}

} // namespace mirantepages
