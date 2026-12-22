#pragma once

#include <QString>

#include <vector>

namespace mirantepages {

// The tabs of the tab group, or focus tab group, that shows a view, as a
// plugin page may read them with app.tabs.list(). Temporary tabs are left
// out. See decision 0105.
struct TabList {
    struct Entry {
        QString itemId;
        QString kind;
        QString titlePrefix;   // empty when none
        QString title;         // as stored; may be empty
        // The item's saved address, http or https only, without a user name
        // or password. Empty for none, as for a note.
        QString url;
    };
    QString groupName;   // as stored; may be empty
    bool focus = false;
    std::vector<Entry> tabs;   // tab order
};

} // namespace mirantepages
