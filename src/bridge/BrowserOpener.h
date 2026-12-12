#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace mirantepages {

class ExtensionLink;

// Opens addresses in the system's default browser, with
// QDesktopServices::openUrl() once per address, so the browser opens each as
// a tab; or in Chrome through the extension while it is connected, which
// opens a whole tab group as a Chrome tab group. See
// docs/web-views.md#opening-pages-in-the-browser.
class BrowserOpener : public QObject {
    Q_OBJECT
public:
    // Where open() sends the addresses.
    enum class Target { DefaultBrowser, Chrome };

    explicit BrowserOpener(QObject *parent = nullptr);
    ~BrowserOpener() override;

    // Opens the http and https addresses of urls, in order, and ignores the
    // others. tabGroupName and colour describe a whole tab group; they are
    // empty for single pages, and only Chrome uses them. For the default
    // browser, returns how many the handler opened; for Chrome, how many were
    // sent to the extension, or 0 while it is not connected.
    int open(const QList<QUrl> &urls, const QString &tabGroupName = {}, const QString &colour = {},
             Target target = Target::DefaultBrowser);

    // Whether Target::Chrome can open pages: the extension is connected.
    bool chromeAvailable() const;

    // The menu texts: "Open in Browser" for the default browser, and "Open in
    // Chrome" for Chrome.
    QString actionText() const;
    QString chromeActionText() const;

    // The extension's side. Null, the default, always uses the handler. It
    // must outlive this object.
    void setExtension(ExtensionLink *link);

    // Opens one address. The default calls QDesktopServices::openUrl();
    // tests record the addresses instead.
    void setUrlHandler(std::function<bool(const QUrl &url)> handler);

    // The http and https addresses of urls, in order. Pure, for tests.
    static QList<QUrl> openable(const QList<QUrl> &urls);

private:
    std::function<bool(const QUrl &)> m_handler;
    ExtensionLink *m_extension = nullptr;
};

} // namespace mirantepages
