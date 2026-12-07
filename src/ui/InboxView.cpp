#include "ui/InboxView.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"
#include "ui/DragData.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QDateTime>
#include <QDrag>
#include <QHeaderView>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QSet>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

enum Column { TitleColumn, AddressColumn, ArrivedColumn, FromColumn, ColumnCount };

// When an entry arrived, in this computer's time zone and the locale's short
// format. A date that cannot be read is shown as stored.
QString localDateTime(const QString &addedAt)
{
    const QDateTime when = QDateTime::fromString(addedAt, Qt::ISODate);
    if (!when.isValid())
        return addedAt;
    return QLocale().toString(when.toLocalTime(), QLocale::ShortFormat);
}

QString entryId(const QTreeWidgetItem *row) { return row->data(TitleColumn, Qt::UserRole).toString(); }

// The list, whose drags carry the selected entries' ids for the sidebar.
class InboxList : public QTreeWidget {
public:
    using QTreeWidget::QTreeWidget;

protected:
    QStringList mimeTypes() const override { return {dragdata::inboxMimeType()}; }

    // The ids in list order, whatever the order of the selection.
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        QList<QTreeWidgetItem *> sorted = items;
        std::sort(sorted.begin(), sorted.end(), [this](QTreeWidgetItem *a, QTreeWidgetItem *b) {
            return indexOfTopLevelItem(a) < indexOfTopLevelItem(b);
        });
        QStringList ids;
        for (const QTreeWidgetItem *row : sorted)
            ids.append(entryId(row));
        return dragdata::makeInbox(ids);
    }

    // The base class removes the dragged rows after a move. Here the drop
    // target files the entries, and the model's change refills the list.
    void startDrag(Qt::DropActions supportedActions) override
    {
        const QList<QTreeWidgetItem *> items = selectedItems();
        if (items.isEmpty())
            return;
        auto *drag = new QDrag(this);
        drag->setMimeData(mimeData(items));
        drag->exec(supportedActions, Qt::MoveAction);
    }
};

} // namespace

struct InboxView::Private {
    Private(const Model &model, const KindRegistry &kinds) : model(model), kinds(kinds) {}

    const Model &model;
    const KindRegistry &kinds;
    QTreeWidget *list = nullptr;
    QAction *moveAction = nullptr;
    QAction *newTabGroupAction = nullptr;
    QAction *removeAction = nullptr;

    QStringList selectedIds() const
    {
        QStringList ids;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            const QTreeWidgetItem *row = list->topLevelItem(i);
            if (row->isSelected())
                ids.append(entryId(row));
        }
        return ids;
    }

    // Selects the rows of ids, and makes the first of them current.
    void select(const QStringList &ids)
    {
        const QSet<QString> wanted(ids.cbegin(), ids.cend());
        list->clearSelection();
        QTreeWidgetItem *first = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            QTreeWidgetItem *row = list->topLevelItem(i);
            if (!wanted.contains(entryId(row)))
                continue;
            if (!first) {
                first = row;
                list->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
            }
            row->setSelected(true);
        }
    }

    // The list is made again on every change, as the Inbox is short, keeping
    // the selection of the entries still present.
    void fill()
    {
        const QStringList selected = selectedIds();
        {
            const QSignalBlocker blocker(list);
            list->clear();
            for (const InboxEntry *entry : model.inboxEntries()) {
                const Item &item = entry->item;
                const ItemKind *kind = kinds.find(item.kind);
                auto *row = new QTreeWidgetItem(list);
                row->setData(TitleColumn, Qt::UserRole, entry->id);
                row->setIcon(TitleColumn, lineIcon(kind ? kind->iconName() : QStringLiteral("unknown")));
                row->setText(TitleColumn, displaynames::itemTitle(item, kind));
                const QString address = kind ? kind->address(item.config) : QString();
                row->setText(AddressColumn, address);
                row->setToolTip(AddressColumn, address);
                row->setText(ArrivedColumn, localDateTime(item.addedAt));
                row->setToolTip(ArrivedColumn, item.addedAt);
                row->setText(FromColumn, entry->suggestedName);
            }
            select(selected);
        }
        updateActions();
    }

    void updateActions()
    {
        const bool any = !list->selectedItems().isEmpty();
        moveAction->setEnabled(any);
        newTabGroupAction->setEnabled(any);
        removeAction->setEnabled(any);
    }
};

InboxView::InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(model, kinds))
{
    d->list = new InboxList(this);
    d->list->setObjectName(QStringLiteral("inboxList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Title"), tr("Address"), tr("Arrived"), tr("From")});
    d->list->setRootIsDecorated(false);
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setDragEnabled(true);
    d->list->setDragDropMode(QAbstractItemView::DragOnly);
    d->list->setDefaultDropAction(Qt::MoveAction);
    d->list->setContextMenuPolicy(Qt::CustomContextMenu);
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(ArrivedColumn, QHeaderView::ResizeToContents);
    d->list->header()->setSectionResizeMode(FromColumn, QHeaderView::ResizeToContents);

    // The commands act on the selection. Their keys work while the focus is
    // in the view.
    const auto addCommand = [this](const QString &objectName, const QString &text,
                                   const QList<QKeySequence> &keys,
                                   void (InboxView::*signal)(const QStringList &)) {
        auto *action = new QAction(text, this);
        action->setObjectName(objectName);
        action->setShortcuts(keys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(action, &QAction::triggered, this, [this, signal] {
            const QStringList ids = selectedIds();
            if (!ids.isEmpty())
                emit(this->*signal)(ids);
        });
        addAction(action);
        return action;
    };
    QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
#ifdef Q_OS_MACOS
    removeKeys.append(QKeySequence(Qt::Key_Backspace));
#endif
    d->moveAction = addCommand(QStringLiteral("inboxMove"), tr("Move to…"), {QKeySequence(Qt::Key_M)},
                               &InboxView::moveRequested);
    d->newTabGroupAction = addCommand(QStringLiteral("inboxNewTabGroup"), tr("New Tab Group from Selection…"), {},
                                      &InboxView::newTabGroupRequested);
    d->removeAction = addCommand(QStringLiteral("inboxDelete"), tr("Delete"), removeKeys,
                                 &InboxView::removeRequested);

    auto *toolBar = new QToolBar(this);
    toolBar->setObjectName(QStringLiteral("inboxToolBar"));
    toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    toolBar->addAction(d->moveAction);
    toolBar->addAction(d->newTabGroupAction);
    toolBar->addAction(d->removeAction);

    connect(d->list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (!d->list->itemAt(pos))
            return;
        QMenu menu(this);
        menu.addAction(d->moveAction);
        menu.addAction(d->newTabGroupAction);
        menu.addSeparator();
        menu.addAction(d->removeAction);
        menu.exec(d->list->viewport()->mapToGlobal(pos));
    });
    connect(d->list, &QTreeWidget::itemSelectionChanged, this, [this] { d->updateActions(); });

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(toolBar);
    layout->addWidget(d->list, 1);

    const auto refill = [this] { d->fill(); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::inboxEntryAdded, this, refill);
    connect(&model, &Model::inboxEntryChanged, this, refill);
    connect(&model, &Model::inboxEntryRemoved, this, refill);
    d->fill();
}

InboxView::~InboxView() = default;

int InboxView::rowCount() const { return d->list->topLevelItemCount(); }

QStringList InboxView::selectedIds() const { return d->selectedIds(); }

void InboxView::setSelectedIds(const QStringList &ids)
{
    d->select(ids);
    d->updateActions();
}

// Stubs from task T0 of the M3 plan.
void InboxView::setPageServices(PageServices *) {}

void InboxView::preview(const QString &) {}

int InboxView::previewCount() const { return 0; }

} // namespace mirantepages
