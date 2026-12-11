// Adapted from mirante-core src/ui/SidebarDelegate.h.
#pragma once

#include <QIcon>
#include <QRect>
#include <QSize>
#include <QStyledItemDelegate>

namespace mirantepages {

// Draws the sidebar's rows: group pills, the muted Focus heading, the markers of projects and tasks,
// closed tasks dimmed, counts at the right, and the focus marker at the right
// of an item in a focus tab group.
class SidebarDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit SidebarDelegate(QObject *parent = nullptr);
    static constexpr qreal dimmedOpacity = 0.5;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    static QRect countRect(const QStyleOptionViewItem &option, const QModelIndex &index);
    static QRect focusMarkerRect(const QStyleOptionViewItem &option, const QModelIndex &index);
    // The marker of a task without a colour, as the sidebar draws it. The
    // switcher shows it too.
    static QIcon taskMarker();
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
private:
    QIcon m_projectMarker;
    QIcon m_taskMarker;
};

} // namespace mirantepages
