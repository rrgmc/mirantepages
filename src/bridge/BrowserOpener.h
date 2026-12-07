#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace mirantepages {

class ExtensionLink;

// Opens addresses in the browser: through the extension while it is
// connected, which opens a whole tab group as a Chrome tab group, else with
// QDesktopServices::openUrl() once per address, so the system's default
// browser opens each as a tab. See
// docs/web-views.md#opening-pages-in-the-browser.
class BrowserOpener : public QObject {
    Q_OBJECT
public:
    explicit BrowserOpener(QObject *parent = nullptr);
    ~BrowserOpener() override;

    // Opens the http and https addresses of urls, in order, and ignores the
    // others. tabGroupName and colour describe a whole tab group; they are
    // empty for single pages. Through the extension, returns how many were
    // sent; else how many the handler opened.
    int open(const QList<QUrl> &urls, const QString &tabGroupName = {}, const QString &colour = {});

    // The menu text: "Open in Browser", and "Open in Browser (Chrome)" while
    // the extension is connected.
    QString actionText() const;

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
