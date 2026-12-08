// Adapted from mirante-core src/web/PageArea.h.
#pragma once

#include <QWidget>

#include <memory>

class QWebEngineProfile;
class QWebEngineView;

namespace mirantepages {

class WebPage;

// A WebPage in a view, with a slim bar above it that asks for the clipboard
// and notification permissions, once per site and profile, and a message
// with a Reload button in the page's place when a load fails with a network
// error, or "The page stopped" when its process ends. A server's own error
// page is shown as it is. See docs/web-views.md#page-behaviour.
class PageArea : public QWidget {
    Q_OBJECT
public:
    // The profile must outlive the area. A null profile uses
    // QWebEngineProfile::defaultProfile(), for tests.
    explicit PageArea(QWebEngineProfile *profile, QWidget *parent = nullptr);
    ~PageArea() override;

    WebPage *page() const;
    QWebEngineView *view() const;

    // Loads the page again, bypassing the cache when asked. After a failed
    // load it loads the address that failed, which a plain reload may not
    // know.
    void reload(bool bypassCache = false);

    // Shows the page in a centred column this many pixels wide, at most the
    // area's width; 0 shows it at full width. The failure message stays at
    // full width. See docs/web-views.md#mobile-version.
    void setColumnWidth(int pixels);
    int columnWidth() const;

    // Whether the error or "page stopped" message is shown; for tests.
    bool showsMessage() const;
    QString messageText() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
