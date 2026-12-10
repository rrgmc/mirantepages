#pragma once

#include <QString>

#include <vector>

namespace mirantepages {

class KindRegistry;
class Model;

// The favorite items: items of tab groups whose favorite flag is set. See
// docs/ui.md#favorites.
namespace favorites {

struct Entry {
    QString itemId;
    QString tabGroupId;
    QString title;        // as the sidebar shows it
    QString address;      // the saved address; empty for an item without one
    QString where;        // "Group › Project › Task › Tab group"
    bool closed = false;  // its task is done or archived
};

// Every favorite item in the sidebar's order, by group, project, task, tab
// group and item, except those whose task or project is in the trash. Items
// of done and archived tasks are included, closed.
std::vector<Entry> entries(const Model &model, const KindRegistry &kinds);
// The number of entries().
int count(const Model &model);

} // namespace favorites

} // namespace mirantepages
