// Adapted from mirante-core src/ui/SidebarTree.h.
#pragma once

#include <QPalette>
#include <QPersistentModelIndex>
#include <QTreeView>

#include <optional>

class QContextMenuEvent;
class QDragLeaveEvent;
class QDragMoveEvent;
class QDropEvent;
class QEvent;
class QKeyEvent;
class QMouseEvent;

namespace mirantepages {

// The sidebar's tree view: the rounded selection, the tinted project rows, the
// soft tint of the open row, the row of what the page area shows, and the rail
// in a tab group's colour that runs from its dot along its items.
// AppStyle knows it by its class name, "mirantepages::SidebarTree".
//
// Its selection holds rows of one kind, all shown: a selection model drops
// the other rows before they are selected (decision 0040).
class SidebarTree : public QTreeView {
    Q_OBJECT
public:
    explicit SidebarTree(QWidget *parent = nullptr);
    // The rounded selection's distance from each side of the viewport.
    static constexpr int selectionInset = 6;
    // The keyboard modifiers of the last mouse press, so a click that only
    // selects, with Ctrl or Shift, does not open the row.
    Qt::KeyboardModifiers pressModifiers() const { return lastPressModifiers; }
    // Whether every parent of the row is expanded.
    bool isShown(const QModelIndex &index) const;
    // The row the view last chose a selection command for: the row clicked,
    // or the row a key moved to. Its kind is the selection's.
    QModelIndex selectionTarget() const { return target; }
    // The row that gets the open tint, or an invalid index for none. Sidebar
    // chooses it: see Sidebar::setOpen().
    void setOpenRow(const QModelIndex &index);
    QModelIndex openRow() const { return open; }
    // Sets the model, and the selection model that keeps one kind.
    void setModel(QAbstractItemModel *model) override;
    // Gives the tree the application's colours on background's window colour,
    // whatever the sidebar's are; without one, the sidebar's colours again.
    // Call it again when the application's palette changes.
    void setOwnBackground(const std::optional<QPalette> &background);

signals:
    void enterPressed(const QModelIndex &index);   // Enter or Return, on every platform
    // A double-click on a row without Ctrl, Shift or Meta, once the button is
    // let go, so that a dialog it opens does not take the release.
    void rowDoubleClicked(const QModelIndex &index);
    // The context menu of a row, at a global position: the row under the
    // mouse, or the current row for the Menu key and Shift+F10.
    void menuRequested(const QModelIndex &index, const QPoint &globalPos);

protected:
    QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex &index,
                                                         const QEvent *event = nullptr) const override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
private:
    bool m_ownBackground = false;
    void requestMenuOfCurrent();
    void drawTabGroupRail(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const;
    QRectF dotRect(const QModelIndex &tabGroup) const;

    Qt::KeyboardModifiers lastPressModifiers;
    mutable QPersistentModelIndex target;
    QPersistentModelIndex open;
    QPersistentModelIndex doubleClickedRow;   // until the button is let go
};

} // namespace mirantepages
