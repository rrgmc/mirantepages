// Adapted from mirante-core src/ui/QuickSwitcher.h.
#pragma once

#include <QFrame>
#include <QString>

#include <memory>
#include <vector>

namespace mirantepages {

class ItemIcons;
class KindRegistry;
class GroupFilter;
class Model;

// One entry the switcher can find: a task, a tab group, an item of a tab
// group, or a focus tab group.
struct SwitcherEntry {
    enum class Kind { Task, TabGroup, Item, FocusGroup };
    Kind kind = Kind::TabGroup;
    QString id;           // the task's, the tab group's, the item's or the focus tab group's id
    QString tabGroupId;   // the tab group to open; a tab group's own id; empty for a task or a focus tab group
    QString label;        // the title or the name, as the sidebar shows them
    QString address;      // an item's saved address, matched too; empty for others
    QString detail;       // where it is, such as "Work › backend › SW-1234", or "Focus"
    bool closed = false;  // its task is done or archived: ranked after open ones, dimmed
};

// The Ctrl+K switcher: a line edit over a list of tasks, tab groups and items,
// ranked by fuzzyMatch(). It is a child widget near the top of the window it
// shows over, as Mirante's QuickSwitcher. Enter or a click chooses the
// current row; Escape, or the focus moving out, hides it. See
// docs/ui.md#switcher and docs/plans/m5-finishing-and-release.md#switcher.
class Switcher : public QFrame {
    Q_OBJECT
public:
    // kinds gives an item's title when it has none, and its address.
    Switcher(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~Switcher() override;

    // The icons of items; without it, the kind's line icon.
    void setItemIcons(const ItemIcons *icons);
    // Offers only what the filter shows. See docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);

    // Moves the switcher into window, if it is not there yet, clears the
    // query, lists every candidate and takes the focus.
    void popup(QWidget *window);

    // Every focus tab group, as the sidebar orders them, then every task, tab
    // group and item of the workspace, except those whose task or project is
    // in the trash. Done and archived tasks, and their tab groups and items,
    // are included, closed. A task comes before its tab groups.
    static std::vector<SwitcherEntry> candidates(const Model &model, const KindRegistry &kinds,
                                                 const GroupFilter *filter = nullptr);

    // The entries that match the query, best first. An item matches by its
    // label or its address, whichever scores higher; a match on the address
    // scores less than the same match on the label. At equal scores, open
    // entries come before closed ones, tasks before tab groups and focus tab
    // groups, and those before items, then by label and detail. An empty
    // query keeps the candidates' order, with closed entries moved to the
    // end. Every match is returned; the popup shows at most 200 rows.
    static std::vector<SwitcherEntry> rank(const std::vector<SwitcherEntry> &entries, const QString &query);

    // For tests: the labels of the rows shown, and the query field.
    QStringList shownLabels() const;
    void setQuery(const QString &query);
    void activateRow(int row);

signals:
    void activated(const mirantepages::SwitcherEntry &entry);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
