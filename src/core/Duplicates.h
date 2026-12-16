#pragma once

#include <QString>

#include <vector>

namespace mirantepages {

class GroupFilter;
class Model;

// Pages saved more than once: web items whose saved addresses are the same
// page by samepage::key(). See docs/ui.md#duplicate-pages and decision 0100.
namespace duplicates {

// One saved copy of a page: an item of a tab group, or of an Inbox entry.
struct Copy {
    QString itemId;
    QString tabGroupId;   // empty for an Inbox entry
    QString entryId;      // empty for an item of a tab group
    bool isInbox() const { return !entryId.isEmpty(); }
};

// The copies of one page, two or more.
struct Set {
    QString key;   // samepage::key() of their addresses
    std::vector<Copy> copies;
};

// Every page saved more than once, in the order of its first copy. Copies
// are web items of tab groups in the sidebar's order (groups, projects, then
// tasks, active ones before closed ones), then of Inbox entries by addedAt.
// Items whose task or project is in the trash are left out; with a filter,
// so is what it hides.
std::vector<Set> find(const Model &model, const GroupFilter *filter = nullptr);

} // namespace duplicates

} // namespace mirantepages
