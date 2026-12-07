#pragma once

#include <QList>
#include <QString>
#include <QUrl>

namespace mirantepages {

// What BrowserOpener needs from the extension's side. ExtensionServer is the
// real one; tests fake it. See docs/plans/m4-browser-extension.md#browseropener.
class ExtensionLink {
public:
    virtual ~ExtensionLink() = default;
    // True while the extension is connected and speaks the app's protocol.
    virtual bool extensionConnected() const = 0;
    // Asks the extension to open urls in Chrome. With a groupName, they open
    // as a new Chrome tab group with that name and colour, a Chrome colour
    // name such as "blue".
    virtual void openTabs(const QList<QUrl> &urls, const QString &groupName, const QString &colour) = 0;
};

} // namespace mirantepages
