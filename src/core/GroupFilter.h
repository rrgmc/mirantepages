#pragma once

#include "core/Entities.h"

#include <QObject>
#include <QString>

#include <vector>

namespace mirantepages {

class Model;

// The toolbar's group filter: all groups, the default, or one group. While
// one group is chosen, every view shows only what belongs to it. A project,
// task, tab group or item of a tab group belongs to the group of its
// project. An Inbox entry or a focus tab group belongs to the group it was
// made under, its `group` field; one made with no filter belongs to no
// group, and shows only with all groups. See docs/ui.md#group-filter.
//
// The filter changes nothing in the workspace. It falls back to all groups
// when its group is removed, or is unknown after a reset.
class GroupFilter : public QObject {
    Q_OBJECT
public:
    explicit GroupFilter(const Model &model, QObject *parent = nullptr);
    ~GroupFilter() override;

    // The chosen group's id; empty for all groups.
    QString groupId() const;
    bool isAll() const;
    // An unknown id chooses all groups. Emits changed() when the choice
    // differs.
    void setGroupId(const QString &groupId);

    bool showsGroup(const QString &groupId) const;
    bool showsProject(const QString &projectId) const;
    bool showsTask(const QString &taskId) const;
    bool showsTabGroup(const QString &tabGroupId) const;
    // An item of a tab group by its task's group, an Inbox entry's item by
    // its entry. False for an unknown id while a group is chosen.
    bool showsItem(const QString &itemId) const;
    bool showsInboxEntry(const InboxEntry &entry) const;
    bool showsFocusGroup(const FocusGroup &focusGroup) const;

    // The model's lists, without what the filter hides.
    std::vector<const Group *> groups() const;                 // unsorted
    std::vector<const InboxEntry *> inboxEntries() const;      // by addedAt, then id
    std::vector<const FocusGroup *> focusGroups() const;       // by order, then id

signals:
    void changed();

private:
    const Model &m_model;
    QString m_groupId;
    void checkGroup();
};

// The filter's checks, for code that may run without one: a null filter
// shows everything.
namespace groupfilter {
bool showsGroup(const GroupFilter *filter, const QString &groupId);
bool showsTask(const GroupFilter *filter, const QString &taskId);
bool showsTabGroup(const GroupFilter *filter, const QString &tabGroupId);
bool showsItem(const GroupFilter *filter, const QString &itemId);
bool showsInboxEntry(const GroupFilter *filter, const InboxEntry &entry);
bool showsFocusGroup(const GroupFilter *filter, const FocusGroup &focusGroup);
// The id for the `group` of a new Inbox entry or focus tab group: empty
// without a filter or with all groups.
QString groupOfNew(const GroupFilter *filter);
} // namespace groupfilter

} // namespace mirantepages
