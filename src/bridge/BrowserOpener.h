#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace mirantepages {

// Opens addresses in the browser. In M3 it calls QDesktopServices::openUrl()
// once per address, so the system's default browser opens each as a tab. M4
// adds the path through the extension, which opens a whole tab group as a
// Chrome tab group. See docs/web-views.md#opening-pages-in-the-browser.
class BrowserOpener : public QObject {
    Q_OBJECT
public:
    explicit BrowserOpener(QObject *parent = nullptr);
    ~BrowserOpener() override;

    // Opens the http and https addresses of urls, in order, and ignores the
    // others. tabGroupName and colour describe a whole tab group, for M4;
    // they are empty for single pages. Returns how many were opened.
    int open(const QList<QUrl> &urls, const QString &tabGroupName = {}, const QString &colour = {});

    // The menu text: "Open in Browser". M4 adds " (Chrome)" while the
    // extension is connected.
    QString actionText() const;

    // Opens one address. The default calls QDesktopServices::openUrl();
    // tests record the addresses instead.
    void setUrlHandler(std::function<bool(const QUrl &url)> handler);

    // The http and https addresses of urls, in order. Pure, for tests.
    static QList<QUrl> openable(const QList<QUrl> &urls);

private:
    std::function<bool(const QUrl &)> m_handler;
};

} // namespace mirantepages
