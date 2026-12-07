// Stub from task T0. Task T6 implements it.
#include "ui/Sidebar.h"

#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"

#include <QVBoxLayout>

namespace mirantepages {

struct Sidebar::Private {
    SidebarModel *model = nullptr;
    SidebarTree *tree = nullptr;
};

Sidebar::Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
    d->model = new SidebarModel(model, kinds, this);
    d->tree = new SidebarTree(this);
    d->tree->setModel(d->model);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(d->tree);
}

Sidebar::~Sidebar() = default;

SidebarModel *Sidebar::model() const { return d->model; }
SidebarTree *Sidebar::tree() const { return d->tree; }
void Sidebar::setShowClosedTasks(bool show) { d->model->setShowClosedTasks(show); }
bool Sidebar::showClosedTasks() const { return d->model->showClosedTasks(); }
void Sidebar::expandAll() {}
void Sidebar::collapseAll() {}
SidebarState Sidebar::state() const { return {}; }
void Sidebar::setState(const SidebarState &) {}
void Sidebar::reveal(const QString &) {}
void Sidebar::changeEvent(QEvent *event) { QWidget::changeEvent(event); }

} // namespace mirantepages
