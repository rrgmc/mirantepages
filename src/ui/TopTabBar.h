// Adapted from mirante-core src/ui/RootTabBar.h.
#pragma once

#include <QString>
#include <QTabBar>

class QContextMenuEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QMouseEvent;
class QPaintEvent;

namespace mirantepages {

// The bar of open tab groups, the Inbox and the Trash. Each tab holds a tab
// group id, kInboxId or kTrashId.
//
// Tabs reorder by dragging. A tab group's tab dragged well out of the bar,
// and released outside it, asks to go to a new window. An item dragged from
// a tab strip or the sidebar (a dragdata item row) can be dropped on a tab
// group's tab, which moves the item there.
class TopTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit TopTabBar(QWidget *parent = nullptr);
    int indexOfTab(const QString &id) const;   // tab group id, kInboxId or kTrashId; -1 if absent
    QString idAt(int index) const;
signals:
    void tabPressed(int index);
    void detachRequested(int index);                          // dragged out of the bar
    void itemDropped(int index, const QString &itemId);       // an item row dropped on a tab group's tab
    void menuRequested(int index, const QPoint &globalPos);   // a tab's context menu
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;   // middle click: tabCloseRequested
    void contextMenuEvent(QContextMenuEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
};

} // namespace mirantepages
