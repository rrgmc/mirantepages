#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>

#include <vector>

namespace mirantepages {

class GroupFilter;
class Model;

// When two web addresses are the same page, and which saved items hold one.
// The extension's findPages, Show Selected in Sidebar (F5) on a temporary
// tab and the "Add to" picker for links use it. See docs/browser-extension.md#pages-already-saved.
namespace samepage {

// The form of an address that is compared: without a trailing slash at the
// end of its path, without an empty fragment ("#"), and fully encoded. Two
// addresses with the same key are the same page. Empty for an address that
// is not http or https, or has no host.
QString key(const QUrl &address);

// The web items of tab groups whose saved address is the same page as
// address, in the sidebar's order: groups, projects, then tasks, active ones
// before closed ones. Items whose task or project is in the trash are left
// out. Empty for an address without a key.
QStringList savedItems(const Model &model, const QUrl &address);

// A place that holds a page: a tab group, named by its first item that holds
// the page, or the Inbox, named by its first entry that holds it.
struct Place {
    QString tabGroupId;   // empty for the Inbox
    QString itemId;       // the first item that holds the page
    QString entryId;      // the Inbox entry of itemId; empty for a tab group
    bool isInbox() const { return tabGroupId.isEmpty(); }
};

// The places whose web items are the same page as address, each once: tab
// groups in the sidebar's order, of active and closed tasks, then the Inbox.
// Those the group filter hides are left out, as are items whose task or
// project is in the trash. Empty for an address without a key. See
// docs/ui.md#links-from-other-apps.
std::vector<Place> places(const Model &model, const QUrl &address, const GroupFilter *filter = nullptr);

} // namespace samepage

} // namespace mirantepages
