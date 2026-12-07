// Stub from task T0. Task T6 implements it.
#include "ui/SidebarModel.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"

namespace mirantepages {

struct SidebarModel::Private {
    bool showClosedTasks = false;
};

SidebarModel::SidebarModel(const Model &, const KindRegistry &, QObject *parent)
    : QAbstractItemModel(parent), d(std::make_unique<Private>())
{
}

SidebarModel::~SidebarModel() = default;

void SidebarModel::setShowClosedTasks(bool show)
{
    beginResetModel();
    d->showClosedTasks = show;
    endResetModel();
}

bool SidebarModel::showClosedTasks() const { return d->showClosedTasks; }
QModelIndex SidebarModel::indexOf(const QString &) const { return {}; }
QModelIndex SidebarModel::index(int, int, const QModelIndex &) const { return {}; }
QModelIndex SidebarModel::parent(const QModelIndex &) const { return {}; }
int SidebarModel::rowCount(const QModelIndex &) const { return 0; }
int SidebarModel::columnCount(const QModelIndex &) const { return 1; }
QVariant SidebarModel::data(const QModelIndex &, int) const { return {}; }
Qt::ItemFlags SidebarModel::flags(const QModelIndex &index) const { return QAbstractItemModel::flags(index); }

} // namespace mirantepages
