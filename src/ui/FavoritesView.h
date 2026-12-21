#pragma once

#include <QStringList>
#include <QWidget>

#include <memory>

namespace mirantepages {

class EntityActions;
class GroupFilter;
class ItemIcons;
class KindRegistry;
class Model;

// The favorite items, shown in the page area like the Inbox and the Trash,
// on two tabs. Favorites: one row per item, in the sidebar's order
// (favorites::entries()). Columns: title with the item's icon, where
// ("Group › Project › Task › Tab group") and address. Shortcuts: one row per
// item with keys (itemshortcuts::entries()), of every group. Columns: the
// keys, marked when two items share them, title with the item's icon, and
// where. On both, items of done and archived tasks are dimmed, and a
// double-click or Enter opens the row's item. Delete takes the selected rows
// out of Favorites, or takes their shortcuts away. The menus hold Open, Show
// in Sidebar and EntityActions::fillFavoritesMenu() or fillShortcutsMenu().
// See docs/ui.md#favorites and docs/ui.md#item-shortcuts.
class FavoritesView : public QWidget {
    Q_OBJECT
public:
    FavoritesView(const Model &model, const KindRegistry &kinds, EntityActions &actions,
                  QWidget *parent = nullptr);
    ~FavoritesView() override;

    // The icons of items; without it, the kind's line icon.
    void setItemIcons(const ItemIcons *icons);
    // Lists only the items the filter shows; without one, every item. See
    // docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);

    QStringList shownIds() const;      // for tests: the item ids of Favorites, in order
    QStringList shortcutIds() const;   // for tests: the item ids of Shortcuts, in order
    // The selected item ids of the tab shown, in order.
    QStringList selectedIds() const;
    void select(const QStringList &itemIds);   // on the tab shown
    void open(const QString &itemId);  // as a double-click on its row, on the tab shown
    void showShortcuts(bool on);       // shows the Shortcuts tab, else Favorites
    bool showsShortcuts() const;

signals:
    // Open: the window opens the tab group at the item and selects its
    // row in the sidebar.
    void openRequested(const QString &tabGroupId, const QString &itemId);
    // Show in Sidebar: the item's row.
    void revealRequested(const QString &itemId);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
