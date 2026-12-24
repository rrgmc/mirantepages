#pragma once

#include "kinds/ItemView.h"

#include <memory>

class QAbstractButton;
class QLabel;
class QLineEdit;

namespace mirantepages {

class ItemContext;

// The view of a Web page item that opens only in the browser
// (config.browserOnly, decision 0089), for sites that refuse to work in the
// app, such as Google's sign-in for a personal account. It loads no page: it
// is a light view, so staged loading and the pool of hidden pages skip it.
//
// The body shows the site's host, a line that says the page opens in the
// browser, an Open in Browser button, an Open in Chrome button while the
// extension is connected, and how to show the page here again. Open in
// Browser uses the default browser; Open in Chrome the extension (decision
// 0087).
// The toolbar holds the saved address, read only, Copy Address and Open in
// Browser. Ctrl+Shift+O opens the saved address in the browser, as in
// WebView.
// See docs/web-views.md#pages-that-open-only-in-the-browser.
class BrowserOnlyView : public ItemView {
    Q_OBJECT
public:
    explicit BrowserOnlyView(ItemContext &context, QWidget *parent = nullptr);
    ~BrowserOnlyView() override;

    QWidget *toolbar() const override;
    void configChanged() override;
    QUrl currentUrl() const override;
    void focusBody() override;

    // For tests.
    QLabel *hostLabel() const;
    QAbstractButton *openButton() const;
    QAbstractButton *chromeButton() const;
    QLineEdit *addressField() const;

protected:
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
