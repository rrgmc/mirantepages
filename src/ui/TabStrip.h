#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QTabBar>
#include <QUrl>

#include <memory>

class QContextMenuEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QKeyEvent;
class QMimeData;
class QMouseEvent;
class QPaintEvent;
class QStyleOptionTab;

namespace mirantepages {

// The tabs of one tab group: its items in order, each with its icon and
// title, and its temporary tabs in italics. Each tab's data is its item id,
// or an id made by temporaryId() for a temporary tab. See docs/ui.md#tabs.
//
// TabGroupView puts the temporary tabs after the items. The first temporary
// tab after an item's tab is wider by separatorGap on its left, where the
// strip draws a thin vertical separator line. See decision 0048.
//
// Tabs can be dragged to reorder them. QTabBar moves the tabs while the drag
// goes on, and its tabMoved() reports each tab passed over, so the strip
// reports a finished reorder once, with tabDragged(), when the tab is let
// go. A tab dragged well below the strip starts a drag of its item, as a
// sidebar item row (dragdata::makeRow), to drop on a sidebar tab group; the
// tabs it passed go back first. Tabs have no close button, so a slip of the
// mouse removes nothing; a middle click asks for closeRequested(), which
// closes a temporary tab only. A focus tab group's strip is closable
// (setClosable()): its tabs have close buttons, which ask for
// closeRequested() too. A temporary tab shows a Keep button, on the side
// opposite the close button. A plain
// double-click on a tab asks for editRequested(), once the button is let go.
// Links dropped on the strip, or pasted with Ctrl+V while it has focus, are
// reported with the index they go to. A click on a tab gives the strip focus.
//
// Several tabs can be selected, as in Chrome: Ctrl+click (Command+click on
// macOS) adds or removes a tab, Shift+click selects the tabs from the last
// one clicked. The current tab is always selected; any other change of the
// current tab selects it alone. A press on a selected tab keeps the
// selection, so the selected tabs can be dragged together: along the strip
// tabDragged() reports the pressed tab, and out of it they leave as one drag
// of their items. A click without a drag then selects that tab alone. The
// selected tabs other than the current one have a light fill of the
// highlight colour.
class TabStrip : public QTabBar {
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = nullptr);
    ~TabStrip() override;

    int indexOfItem(const QString &id) const;   // an item id or a temporary id; -1 if absent
    QString itemAt(int index) const;
    bool isTemporary(int index) const;
    static QString temporaryId();                // a new "temporary:<n>"
    static bool isTemporaryId(const QString &id);
    // Close buttons on every tab, which ask for closeRequested(), as in a
    // focus tab group, whose tabs close by removing their references. Off by
    // default.
    void setClosable(bool closable);
    bool isClosable() const;
    // Shows or hides the Keep button of a temporary tab. TabGroupView calls it
    // when it adds one, and when Keep makes it an item's tab.
    void setKeepButton(int index, bool shown);
    // Whether the separator goes left of this tab: the first temporary tab
    // after an item's tab.
    bool startsTemporaryTabs(int index) const;
    // The room left of that tab for the separator, in pixels.
    static constexpr int separatorGap = 11;
    // Measures the tabs again when the separator now goes left of another
    // tab. QTabBar keeps each tab's width when tabs move, so TabGroupView
    // calls this after it moves tabs. The strip calls it itself after a drag,
    // when a tab comes or goes, and when a Keep button comes or goes.
    void updateSeparator();
    // The addresses of dropped or pasted data: its URLs that are not local
    // files, else each line of its text that has a scheme and a host.
    static QList<QUrl> addressesOf(const QMimeData *data);

    // The ids of the selected tabs, in tab order; the current tab's alone
    // when nothing else is selected, and empty without tabs.
    QStringList selectedIds() const;
    bool isSelected(int index) const;
    // Selects these tabs and the current one; ids not in the strip are left out.
    void setSelectedIds(const QStringList &ids);

signals:
    void closeRequested(int index);
    void keepRequested(int index);
    void editRequested(int index);   // a double-click without Ctrl or Shift
    void urlsDropped(int index, const QList<QUrl> &urls);   // also pasted, at the current tab + 1
    void menuRequested(int index, const QPoint &globalPos); // index -1 on the empty part of the strip
    // A tab dragged along the strip was let go, and the order changed. id
    // is the dragged tab's. The strip shows the order the user made; other
    // selected tabs, which move with it, have not moved yet.
    void tabDragged(const QString &id);
    void selectionChanged();

protected:
    // Starts the drag of items' tabs out of the strip, the selected ones in
    // tab order, and returns when it ends. Virtual for tests.
    virtual void startItemDrag(const QStringList &ids);

    QSize tabSizeHint(int index) const override;
    void initStyleOption(QStyleOptionTab *option, int tabIndex) const override;
    void tabInserted(int index) override;
    void tabRemoved(int index) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    // The wheel scrolls the tabs sideways, one tab a notch, and never
    // changes the current tab. See docs/ui.md#tabs.
    void wheelEvent(QWheelEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
