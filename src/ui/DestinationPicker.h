#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

#include <memory>

namespace mirantepages {

class GroupFilter;
class Model;

// The dialog that "Move to…" opens, to choose a tab group, or a task in Task
// mode. See docs/ui.md#destination-picker and
// docs/plans/m2-editing-and-sync.md#destinationpicker.
//
// A search field at the top, focused, filters rows whose name, or a parent's
// name, holds each word of the text, ignoring case; parents of a match stay.
// In TabGroup mode, recent destinations come first, as "Task › Tab group",
// skipping ids no longer in the model or not in an active task outside the
// trash. The tree lists groups, projects, active tasks not in the trash, and
// their tab groups; each task ends with "New tab group in this task…". Task
// mode has no recent destinations and no tab groups. Enter or a double click
// chooses the current row when it is a destination; OK is enabled only then.
// With setOffersInbox(), an "Inbox" row comes first, chosen, and
// chosenId() gives kInboxId for it.
class DestinationPicker : public QDialog {
    Q_OBJECT
public:
    enum class Mode { TabGroup, Task };
    DestinationPicker(const Model &model, Mode mode, const QStringList &recentTabGroupIds,
                      QWidget *parent = nullptr);
    ~DestinationPicker() override;
    // The chosen tab group, or task in Task mode or for a new tab group.
    QString chosenId() const;
    bool wantsNewTabGroup() const;   // "New tab group in this task…" was chosen
    // Left out of the choices: the tab group or task being moved, so it is
    // not offered as its own destination.
    void setExcluded(const QString &id);
    // Offers the Inbox before the other rows, in TabGroup mode, and makes it
    // the current row. Links from other apps use it. See decision 0065.
    void setOffersInbox(bool offers);
    // Lists only the groups the filter shows, and recent tab groups in them.
    // See docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);
    // For tests.
    void setFilter(const QString &text);
    void choose(const QString &id, bool newTabGroup = false);   // makes the row current, as a click does
    QStringList shownIds() const;    // destinations shown, in order: recent first, then the tree
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
