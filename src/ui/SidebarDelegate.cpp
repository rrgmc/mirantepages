// Stub from task T0. Task T6 implements it.
#include "ui/SidebarDelegate.h"

namespace mirantepages {

SidebarDelegate::SidebarDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

void SidebarDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyledItemDelegate::paint(painter, option, index);
}

QSize SidebarDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    return QStyledItemDelegate::sizeHint(option, index);
}

QRect SidebarDelegate::countRect(const QStyleOptionViewItem &, const QModelIndex &) { return {}; }

void SidebarDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
}

} // namespace mirantepages
