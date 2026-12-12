#include "ui/TrashView.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/EntityActions.h"
#include "ui/SidebarModel.h"
#include "ui/TrashDetails.h"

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
    const GroupFilter *filter = nullptr;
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
        std::vector<const Group *> groups;
        for (const Group *group : sorting::sortedGroups(model.groups())) {
            if (groupfilter::showsGroup(filter, group->id))
                groups.push_back(group);
        }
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

    // The selected projects and tasks, in the list's order. A task whose
    // project is selected too is left out: it goes with its project.
    void selected(QStringList *projectIds, QStringList *taskIds) const
    {
        for (QTreeWidgetItemIterator it(list, QTreeWidgetItemIterator::Selected); *it; ++it) {
            if (kindOf(*it) == SidebarModel::Kind::Project)
                *projectIds << idOf(*it);
            else if (!((*it)->parent() && (*it)->parent()->isSelected()))
                *taskIds << idOf(*it);
        }
    }

    void updateButtons()
    {
        const bool selected = !list->selectedItems().isEmpty();
        restore->setEnabled(selected);
        remove->setEnabled(selected);
        empty->setEnabled(list->topLevelItemCount() > 0);
    }

    void restoreSelected()
    {
        QStringList projectIds;
        QStringList taskIds;
        selected(&projectIds, &taskIds);
        for (const QString &id : std::as_const(projectIds))
            actions.restoreProject(id);
        for (const QString &id : std::as_const(taskIds))
            actions.restoreTask(id);
    }

    void removeSelected()
    {
        QStringList projectIds;
        QStringList taskIds;
        selected(&projectIds, &taskIds);
        actions.removeTrashed(projectIds, taskIds);
    }

    // Shows what the row held, as text, in a window of its own.
    void showDetails(QWidget *parent, const QTreeWidgetItem *row)
    {
        if (!row)
            return;
        auto *dialog = new TrashDetailsDialog(model, idOf(row), parent);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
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
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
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
    // The menu acts on the selected rows; a right click on a row outside
    // the selection selects that row alone first, and one on the empty space
    // clears the selection. Empty Trash… is always there.
    connect(d->list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *row = d->list->itemAt(pos);
        if (!row)
            d->list->clearSelection();
        else if (!row->isSelected())
            d->list->setCurrentItem(row);
        QMenu menu(this);
        menu.setObjectName(QStringLiteral("trashMenu"));
        const QList<QTreeWidgetItem *> rows = d->list->selectedItems();
        if (rows.size() == 1) {
            QTreeWidgetItem *one = rows.front();
            menu.addAction(tr("Details…"), this, [this, one] { d->showDetails(this, one); });
            menu.addSeparator();
        }
        QStringList projectIds;
        QStringList taskIds;
        d->selected(&projectIds, &taskIds);
        d->actions.fillTrashMenu(&menu, projectIds, taskIds);
        menu.exec(d->list->viewport()->mapToGlobal(pos));
    });
    connect(d->list, &QTreeWidget::itemActivated, this,
            [this](QTreeWidgetItem *row) { d->showDetails(this, row); });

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

void TrashView::showDetails(const QString &id)
{
    d->showDetails(this, d->find(id));
}

void TrashView::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter)
        connect(filter, &GroupFilter::changed, this, [this] { d->fill(); });
    d->fill();
}

void TrashView::select(const QString &id)
{
    if (QTreeWidgetItem *row = d->find(id))
        d->list->setCurrentItem(row);
    else
        d->list->clearSelection();
}

} // namespace mirantepages
