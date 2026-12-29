// Adapted from mirante-core src/ui/Sidebar.h.
#pragma once

#include "core/DeviceSettings.h"
#include "ui/SidebarModel.h"

#include <QColor>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <memory>

class QEvent;
class QMenu;

namespace mirantepages {

class KindRegistry;
class Model;
class SidebarModel;
class SidebarTree;

// The sidebar: a header with its buttons, as in Mirante, and the tree.
// The + button and the context menus are filled by MenuFillers, which
// MainWindow takes from EntityActions. See docs/plans/m2-editing-and-sync.md#sidebar.
class Sidebar : public QWidget {
    Q_OBJECT
public:
    using MenuFiller = std::function<void(QMenu *menu, SidebarModel::Kind kind, const QString &id)>;
    // The rows a context menu acts on: all of one kind, in the tree's order.
    using RowsMenuFiller = std::function<void(QMenu *menu, SidebarModel::Kind kind, const QStringList &ids)>;
    // The FocusItem rows a context menu acts on: their item ids, in the
    // tree's order, all in the focus tab group focusGroupId.
    using FocusRowsMenuFiller = std::function<void(QMenu *menu, SidebarModel::Kind kind, const QStringList &ids,
                                                   const QString &focusGroupId)>;

    Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~Sidebar() override;

    SidebarModel *model() const;
    SidebarTree *tree() const;
    void setShowClosedTasks(bool show);   // also checks the filter button
    bool showClosedTasks() const;
    void expandAll();     // projects first, then tasks
    void collapseAll();   // tasks and their tab groups first, then projects
    // Collapses all but the path to the focused row: the current row, else
    // the open row. Tasks first, with the tab groups of the focused row's
    // task, then projects. The focused row's parents are expanded.
    void collapseAllButFocused();
    // Reveals the focused row: the current row, else the open row. Both
    // reveal an item's home row in place of its row under a focus tab
    // group, unless it has none, as an Inbox entry's item.
    void revealFocused();
    // Reveals the open row (see setOpen()), or the home row of a focus tab
    // group's item as revealFocused() does. False when it is not in the
    // tree.
    bool revealOpen();
    // Opens the focused row, its parents and every row under it; or closes
    // the rows under it, and the row itself when none of them was open.
    void setFocusedSubtreeExpanded(bool expand);
    // Gives the tree the focus, with a current row: the focused row, else
    // the first row.
    void focusTree();
    // Collapses every task in the task's group except that task, which stays
    // as it is. Tasks of other groups stay as they are too.
    void collapseOtherTasks(const QString &taskId);
    // Expands or collapses every tab group of the task. Expanding also
    // expands the task, so that its tab groups show; collapsing leaves the
    // task as it is.
    void setTabGroupsExpanded(const QString &taskId, bool expanded);
    // Expands or collapses every row under the row with this id, at all
    // levels. Expanding also expands the row itself; collapsing leaves it as
    // it is, so that its direct children still show.
    void setChildrenExpanded(const QString &id, bool expanded);
    // The window colour of Settings, behind the sidebar; invalid for the
    // system's. Without onTree only the header takes it.
    void setFrameColour(const QColor &colour, bool onTree = true);
    SidebarState state() const;
    void setState(const SidebarState &state);
    void reveal(const QString &id);   // expands its parents and selects it
    // What the page area shows: a tab group id, a focus tab group id,
    // kInboxId, kFavoritesId, kRecentId or kTrashId, empty for none, and the tab group's current item,
    // empty for none. Its row gets a soft tint: the item's row, else the tab
    // group's. For a focus tab group, the item's row is its FocusItem row
    // under that focus tab group, not its home row. When a
    // collapsed row hides it, the nearest row that can be seen takes the
    // tint. It follows rows that open and close, and the model's resets.
    void setOpen(const QString &id, const QString &itemId = {});
    QString openRowId() const;   // the tinted row's id; empty for none

    // The context menu of a row: of the selected rows when it is one of
    // them, else of that row alone. See decision 0040.
    void setMenuFiller(RowsMenuFiller filler);
    // The context menu of FocusItem rows; without it, the RowsMenuFiller
    // fills it, without the focus tab group.
    void setFocusMenuFiller(FocusRowsMenuFiller filler);
    void setAddMenuFiller(MenuFiller filler);   // the + button, with the current row; Inbox and empty id for none
    SidebarModel::Kind currentKind() const;     // Inbox when no row is current
    QString currentId() const;                  // empty when no row is current
    // The selected rows, all of one kind, in the tree's order.
    SidebarModel::Kind selectedKind() const;    // Inbox when none is selected
    QStringList selectedIds() const;
    // The focus tab group of the selected FocusItem rows; empty otherwise.
    QString selectedFocusGroupId() const;

signals:
    void tabGroupOpenRequested(const QString &tabGroupId, const QString &itemId);  // itemId may be empty
    // A focus tab group row, or a FocusItem row with its item.
    void focusGroupOpenRequested(const QString &focusGroupId, const QString &itemId);
    void inboxOpenRequested();
    void trashOpenRequested();
    void favoritesOpenRequested();
    void recentOpenRequested();
    void showClosedTasksChanged(bool show);
    void hideRequested();   // the « button in the header
    // Delete, and Backspace on macOS: the selected rows, else the current one.
    // For FocusItem rows, removeFromFocusRequested() instead.
    void removeRequested(mirantepages::SidebarModel::Kind kind, const QStringList &ids);
    // Delete, and Backspace on macOS, on FocusItem rows: their item ids.
    void removeFromFocusRequested(const QString &focusGroupId, const QStringList &itemIds);
    // F2: the current row. A double-click on an item row: that item. A
    // FocusItem row edits its item, as Kind::Item.
    void editRequested(mirantepages::SidebarModel::Kind kind, const QString &id);
    // Alt+Up and Alt+Down: a row moves before beforeId, empty for the end,
    // as for a drop. One signal per selected row, in the tree's order.
    void moveRequested(mirantepages::SidebarModel::Kind kind, const QString &id, const QString &parentId,
                       const QString &beforeId);
    // Ctrl+D: the tasks become done, or active when done is false.
    void tasksDoneRequested(const QStringList &taskIds, bool done);
    void pageFocusRequested();   // Escape in the tree

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
