#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>

namespace mirantepages {

class Model;

// When two web addresses are the same page, and which saved items hold one.
// The extension's findPages and Show Selected in Sidebar (F5) on a temporary
// tab use it. See docs/browser-extension.md#pages-already-saved.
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

} // namespace samepage

} // namespace mirantepages
