// Stub from task T0. Task T6 implements it.
#include "ui/SidebarTree.h"

namespace mirantepages {

SidebarTree::SidebarTree(QWidget *parent) : QTreeView(parent) {}

void SidebarTree::drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QTreeView::drawRow(painter, option, index);
}

void SidebarTree::keyPressEvent(QKeyEvent *event) { QTreeView::keyPressEvent(event); }
void SidebarTree::changeEvent(QEvent *event) { QTreeView::changeEvent(event); }

} // namespace mirantepages
