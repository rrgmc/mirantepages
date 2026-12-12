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
class RecentlyOpened;

// Recent, shown in the page area like Favorites: two tabs, Changed first,
// then Opened. Changed lists the items of tab groups changed last
// (recent::changed()), Opened the items opened last on this computer
// (recent::opened()). Columns: title with the item's icon, where ("Group ›
// Project › Task › Tab group"), address, and when. Items of done and archived
// tasks are dimmed. A double-click or Enter opens the row's item. On Opened,
// Delete takes the selected rows out of the list. The menu holds Open, Show
// in Sidebar and EntityActions::fillRecentMenu(), and Remove from Recent on
// Opened. See docs/ui.md#recent.
class RecentView : public QWidget {
    Q_OBJECT
public:
    enum class Tab { Changed, Opened };

    RecentView(const Model &model, const KindRegistry &kinds, EntityActions &actions, RecentlyOpened &opened,
               QWidget *parent = nullptr);
    ~RecentView() override;

    // The icons of items; without it, the kind's line icon.
    void setItemIcons(const ItemIcons *icons);
    // Lists only the items the filter shows; without one, every item. See
    // docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);

    Tab currentTab() const;
    void setCurrentTab(Tab tab);

    QStringList shownIds(Tab tab) const;   // for tests: the item ids, in order
    // The selected item ids of the current tab, in order.
    QStringList selectedIds() const;
    void select(const QStringList &itemIds);   // in the current tab
    void open(const QString &itemId);          // as a double-click on its row in the current tab

signals:
    // Open: the window opens the tab group at the item and selects its
    // row in the sidebar.
    void openRequested(const QString &tabGroupId, const QString &itemId);
    // Show in Sidebar: the item's row.
    void revealRequested(const QString &itemId);

protected:
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
