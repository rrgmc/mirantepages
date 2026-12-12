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

// The favorite items, shown in the page area like the Inbox and the Trash:
// one row per item, in the sidebar's order (favorites::entries()). Columns:
// title with the item's icon, where ("Group › Project › Task › Tab group")
// and address. Items of done and archived tasks are dimmed. A double-click
// or Enter opens the row's item; Delete takes the selected rows out of
// Favorites. The menu holds Open, Show in Sidebar and
// EntityActions::fillFavoritesMenu(). See docs/ui.md#favorites.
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

    QStringList shownIds() const;      // for tests: the item ids, in order
    QStringList selectedIds() const;   // the selected item ids, in order
    void select(const QStringList &itemIds);
    void open(const QString &itemId);  // as a double-click on its row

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
