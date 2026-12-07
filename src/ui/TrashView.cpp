#include "ui/TrashView.h"

#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/EntityActions.h"
#include "ui/SidebarModel.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

enum Column { NameColumn, WhereColumn, TrashedColumn, ColumnCount };
enum Role { IdRole = Qt::UserRole, KindRole };

// When an entity went to the trash, in this computer's time zone and the
// locale's short format. A date that cannot be read is shown as stored.
QString localDateTime(const QString &trashedAt)
{
    const QDateTime when = QDateTime::fromString(trashedAt, Qt::ISODate);
    if (!when.isValid())
        return trashedAt;
    return QLocale().toString(when.toLocalTime(), QLocale::ShortFormat);
}

QString joinPlace(const QString &group, const QString &project)
{
    return TrashView::tr("%1 › %2").arg(group, project);
}

template <typename T, typename Before>
std::vector<const T *> sorted(std::vector<const T *> list, Before before)
{
    std::sort(list.begin(), list.end(), [&](const T *a, const T *b) { return before(*a, *b); });
    return list;
}

QString idOf(const QTreeWidgetItem *row) { return row->data(NameColumn, IdRole).toString(); }

SidebarModel::Kind kindOf(const QTreeWidgetItem *row)
{
    return static_cast<SidebarModel::Kind>(row->data(NameColumn, KindRole).toInt());
}

} // namespace

struct TrashView::Private {
    Private(const Model &model, EntityActions &actions) : model(model), actions(actions) {}

    const Model &model;
    EntityActions &actions;
    QTreeWidget *list = nullptr;
    QPushButton *restore = nullptr;
    QPushButton *remove = nullptr;
    QPushButton *empty = nullptr;

    QTreeWidgetItem *addRow(QTreeWidgetItem *parent, SidebarModel::Kind kind, const QString &id,
                            const QString &name, const QString &where, const QString &trashedAt)
    {
        auto *row = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(list);
        row->setData(NameColumn, IdRole, id);
        row->setData(NameColumn, KindRole, static_cast<int>(kind));
        row->setText(NameColumn, name);
        row->setText(WhereColumn, where);
        row->setText(TrashedColumn, localDateTime(trashedAt));
        row->setToolTip(TrashedColumn, trashedAt);
        return row;
    }

    // Trashed projects with all their tasks, then trashed tasks whose project
    // is not trashed, each part in the sidebar's order.
    void fill()
    {
        const QTreeWidgetItem *current = list->currentItem();
        const QString currentId = current ? idOf(current) : QString();

        list->clear();
        const std::vector<const Group *> groups = sorting::sortedGroups(model.groups());
        for (const Group *group : groups) {
            for (const Project *project : sorted(model.projectsOfGroup(group->id), sorting::projectBefore)) {
                if (!project->isTrashed())
                    continue;
                QTreeWidgetItem *row = addRow(nullptr, SidebarModel::Kind::Project, project->id, project->name,
                                              group->name, project->trashedAt);
                for (const Task *task : sorted(model.tasksOfProject(project->id), sorting::taskBefore))
                    addRow(row, SidebarModel::Kind::Task, task->id, task->title,
                           joinPlace(group->name, project->name), task->trashedAt);
            }
        }
        for (const Group *group : groups) {
            for (const Project *project : sorted(model.projectsOfGroup(group->id), sorting::projectBefore)) {
                if (project->isTrashed())
                    continue;
                for (const Task *task : sorted(model.tasksOfProject(project->id), sorting::taskBefore)) {
                    if (task->isTrashed())
                        addRow(nullptr, SidebarModel::Kind::Task, task->id, task->title,
                               joinPlace(group->name, project->name), task->trashedAt);
                }
            }
        }
        list->expandAll();

        if (QTreeWidgetItem *row = find(currentId))
            list->setCurrentItem(row);
        updateButtons();
    }

    QTreeWidgetItem *find(const QString &id) const
    {
        if (id.isEmpty())
            return nullptr;
        for (QTreeWidgetItemIterator it(list); *it; ++it) {
            if (idOf(*it) == id)
                return *it;
        }
        return nullptr;
    }

    QTreeWidgetItem *selectedRow() const
    {
        const QList<QTreeWidgetItem *> rows = list->selectedItems();
        return rows.isEmpty() ? nullptr : rows.front();
    }

    void updateButtons()
    {
        const bool selected = selectedRow() != nullptr;
        restore->setEnabled(selected);
        remove->setEnabled(selected);
        empty->setEnabled(list->topLevelItemCount() > 0);
    }

    void restoreSelected()
    {
        const QTreeWidgetItem *row = selectedRow();
        if (!row)
            return;
        const QString id = idOf(row);
        if (kindOf(row) == SidebarModel::Kind::Project)
            actions.restoreProject(id);
        else
            actions.restoreTask(id);
    }

    void removeSelected()
    {
        const QTreeWidgetItem *row = selectedRow();
        if (!row)
            return;
        const QString id = idOf(row);
        if (kindOf(row) == SidebarModel::Kind::Project)
            actions.removeProject(id);
        else
            actions.removeTask(id);
    }
};

TrashView::TrashView(const Model &model, EntityActions &actions, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(model, actions))
{
    d->list = new QTreeWidget(this);
    d->list->setObjectName(QStringLiteral("trashList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Name"), tr("Where"), tr("Deleted")});
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::SingleSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setContextMenuPolicy(Qt::CustomContextMenu);
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(WhereColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(TrashedColumn, QHeaderView::ResizeToContents);

    d->restore = new QPushButton(tr("Restore"), this);
    d->restore->setObjectName(QStringLiteral("trashRestore"));
    d->remove = new QPushButton(tr("Delete Permanently…"), this);
    d->remove->setObjectName(QStringLiteral("trashDelete"));
    d->empty = new QPushButton(tr("Empty Trash…"), this);
    d->empty->setObjectName(QStringLiteral("trashEmpty"));
    for (QPushButton *button : {d->restore, d->remove, d->empty})
        button->setAutoDefault(false);
    connect(d->restore, &QPushButton::clicked, this, [this] { d->restoreSelected(); });
    connect(d->remove, &QPushButton::clicked, this, [this] { d->removeSelected(); });
    connect(d->empty, &QPushButton::clicked, this, [this] { d->actions.emptyTrash(); });

    connect(d->list, &QTreeWidget::itemSelectionChanged, this, [this] { d->updateButtons(); });
    connect(d->list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QTreeWidgetItem *row = d->list->itemAt(pos);
        if (!row)
            return;
        QMenu menu(this);
        d->actions.fillTrashMenu(&menu, kindOf(row), idOf(row));
        if (!menu.isEmpty())
            menu.exec(d->list->viewport()->mapToGlobal(pos));
    });

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(d->restore);
    buttons->addWidget(d->remove);
    buttons->addStretch(1);
    buttons->addWidget(d->empty);

    auto *layout = new QVBoxLayout(this);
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
    d->fill();
}

TrashView::~TrashView() = default;

QStringList TrashView::shownIds() const
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(d->list); *it; ++it)
        ids.append(idOf(*it));
    return ids;
}

void TrashView::select(const QString &id)
{
    if (QTreeWidgetItem *row = d->find(id))
        d->list->setCurrentItem(row);
    else
        d->list->clearSelection();
}

} // namespace mirantepages
