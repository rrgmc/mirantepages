#pragma once

#include <QDialog>
#include <QList>
#include <QStringList>

#include <memory>

namespace mirantepages {

class EntityActions;
class GroupFilter;
class ItemIcons;
class KindRegistry;
class Model;

// The Duplicate Pages window, from File > Find Duplicate Pages…: the pages
// saved more than once (duplicates::find()), one row per set with a row per
// copy under it. Columns: title with the item's icon, where ("Group ›
// Project › Task › Tab group" or "Inbox") and address. Copies of done and
// archived tasks are dimmed. Go To, a double-click or Enter shows a copy;
// Remove (Delete) and Keep Only This remove copies through
// EntityActions::removeCopies(). The list follows the model and the group
// filter. It does not block the main window. See docs/ui.md#duplicate-pages
// and decision 0100.
class DuplicatesDialog : public QDialog {
    Q_OBJECT
public:
    DuplicatesDialog(const Model &model, const KindRegistry &kinds, EntityActions &actions,
                     QWidget *parent = nullptr);
    ~DuplicatesDialog() override;

    // The icons of items; without it, the kind's line icon.
    void setItemIcons(const ItemIcons *icons);
    // Lists only the copies the filter shows; without one, every copy.
    void setGroupFilter(const GroupFilter *filter);

    // For tests and the buttons. Copies are named by their item ids, also
    // those of Inbox entries.
    QList<QStringList> shownSets() const;   // the item ids of each set, in order
    QStringList selectedIds() const;        // the selected copies, in order
    void select(const QStringList &itemIds);
    void goTo(const QString &itemId);       // as a double-click on its row
    void removeSelected();                  // Remove
    void keepOnly(const QString &itemId);   // Keep Only This

signals:
    // Go To on a copy in a tab group: the window opens the tab group at the
    // item and selects its row in the sidebar.
    void openRequested(const QString &tabGroupId, const QString &itemId);
    // Go To on a copy in the Inbox: the window opens the Inbox and selects
    // the entry.
    void openInboxRequested(const QString &entryId);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
