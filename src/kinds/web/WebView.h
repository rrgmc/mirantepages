#pragma once

#include "kinds/ItemView.h"

#include <QUrl>

#include <functional>
#include <memory>

class QAbstractButton;
class QAction;
class QLineEdit;
class QMenu;

namespace mirantepages {

class ItemContext;
class PageArea;

// The view of a Web page item, or of a temporary tab: the page toolbar and
// a PageArea in the item's profile. See docs/ui.md#the-page-toolbar,
// docs/item-kinds.md#web-page and docs/web-views.md.
//
// The toolbar holds Back, Forward, Reload, the address field, Copy Address,
// Save this page and Back to saved (shown only for an item whose current
// address differs from its saved one, fragments ignored), and Open in
// Browser. Save this page asks before it replaces the saved address. Typing an
// address and pressing Enter loads it without saving it. Ctrl+F opens a find
// bar above the page; Ctrl++, Ctrl+- and Ctrl+0 zoom, and the zoom is saved
// in config.zoom, written only when not 1. Ctrl+Shift+O opens the current
// address in the browser. config.mobile shows the site's mobile version
// (decision 0041); a change reloads the page. config.refresh reloads a
// loaded page every so many seconds, counted from the end of its last load;
// an unloaded page is not loaded for it, and a frozen one waits. These
// shortcuts work while focus is in the view or its toolbar.
//
// An item without a saved address, as a new page made with + is, takes the
// first address loaded in it as its saved address.
//
// The page's own menu is Chromium's, with Open Link in New Window named
// Open Link in Browser, and Add Link to Tab Group after it while the context
// can add links. See decision 0047.
class WebView : public ItemView {
    Q_OBJECT
public:
    explicit WebView(ItemContext &context, QWidget *parent = nullptr);
    ~WebView() override;

    QWidget *toolbar() const override;
    void configChanged() override;
    bool isHeavy() const override;
    bool isLoaded() const override;
    void load() override;
    void unload() override;
    QUrl currentUrl() const override;
    QString pageTitle() const override;
    bool openRequest(QWebEngineNewWindowRequest &request) override;
    void focusAddress() override;
    void focusBody() override;
    bool isAwayFromSaved() const override;
    void backToSaved() override;
    void reload() override;

    // Asks the user to confirm that address becomes the saved address. The
    // default shows a message box; tests replace it.
    void setSaveConfirm(std::function<bool(const QUrl &address)> confirm);

    // For tests.
    PageArea *pageArea() const;   // nullptr while unloaded
    QLineEdit *addressField() const;
    QAbstractButton *savePageButton() const;
    QAbstractButton *backToSavedButton() const;
    double zoom() const;
    bool isMobile() const;
    bool reportsNewerChrome() const;
    bool isAutoRefreshPending() const;   // the wait for an automatic reload runs

private:
    struct Private;
    std::unique_ptr<Private> d;
};

// Whether two addresses count as the same saved address: equal once their
// fragments are removed. Pure, for tests.
bool sameAddress(const QUrl &a, const QUrl &b);
// The text typed in the address field as an address to load: a text with a
// scheme is used as it is if http or https; a text like "example.com/a"
// gets "https://". Empty for text that is no address. Pure, for tests.
QUrl typedAddress(const QString &text);
// Changes Chromium's menu for a page, whose Open Link in New Window action
// is newWindow: that action reads "Open Link in Browser", and, when addLink
// is set and link is an http or https address, an "Add Link to Tab Group"
// action that calls addLink follows it. A menu without newWindow, one not
// shown on a link, gets nothing. Returns the added action, or nullptr. For
// tests, apart from Chromium's menu.
QAction *adaptPageMenu(QMenu *menu, QAction *newWindow, const QUrl &link, const std::function<void()> &addLink);

} // namespace mirantepages
