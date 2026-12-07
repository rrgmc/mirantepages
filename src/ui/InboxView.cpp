#include "ui/InboxView.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/LineIcons.h"

#include <QDateTime>
#include <QHeaderView>
#include <QLocale>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

enum Column { TitleColumn, AddressColumn, AddedColumn, SuggestedNameColumn, ColumnCount };

// The date an entry arrived, in this computer's time zone and the locale's
// short format. A date that cannot be read is shown as stored.
QString localDate(const QString &addedAt)
{
    const QDateTime when = QDateTime::fromString(addedAt, Qt::ISODate);
    if (!when.isValid())
        return addedAt;
    return QLocale().toString(when.toLocalTime().date(), QLocale::ShortFormat);
}

} // namespace

struct InboxView::Private {
    Private(const Model &model, const KindRegistry &kinds) : model(model), kinds(kinds) {}

    const Model &model;
    const KindRegistry &kinds;
    QTreeWidget *list = nullptr;

    // The list is made again on every change; the Inbox is short.
    void fill()
    {
        list->clear();
        for (const InboxEntry *entry : model.inboxEntries()) {
            const Item &item = entry->item;
            const ItemKind *kind = kinds.find(item.kind);
            auto *row = new QTreeWidgetItem(list);
            row->setData(TitleColumn, Qt::UserRole, entry->id);
            row->setIcon(TitleColumn, lineIcon(kind ? kind->iconName() : QStringLiteral("unknown")));
            row->setText(TitleColumn, item.title);
            row->setText(AddressColumn, kind ? kind->address(item.config) : QString());
            row->setText(AddedColumn, localDate(item.addedAt));
            row->setToolTip(AddedColumn, item.addedAt);
            row->setText(SuggestedNameColumn, entry->suggestedName);
        }
    }
};

InboxView::InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(model, kinds))
{
    d->list = new QTreeWidget(this);
    d->list->setObjectName(QStringLiteral("inboxList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Title"), tr("Address"), tr("Added"), tr("Chrome Tab Group")});
    d->list->setRootIsDecorated(false);
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddedColumn, QHeaderView::ResizeToContents);
    d->list->header()->setSectionResizeMode(SuggestedNameColumn, QHeaderView::ResizeToContents);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(d->list);

    const auto refill = [this] { d->fill(); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::inboxEntryAdded, this, refill);
    connect(&model, &Model::inboxEntryChanged, this, refill);
    connect(&model, &Model::inboxEntryRemoved, this, refill);
    d->fill();
}

InboxView::~InboxView() = default;

int InboxView::rowCount() const { return d->list->topLevelItemCount(); }

// T0 stubs. Task T4 implements these.
QStringList InboxView::selectedIds() const { return {}; }
void InboxView::setSelectedIds(const QStringList &) {}

} // namespace mirantepages
