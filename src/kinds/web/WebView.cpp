#include "kinds/web/WebView.h"

#include "kinds/ItemContext.h"
#include "web/PageArea.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct WebView::Private {
    explicit Private(ItemContext &context)
        : context(context)
    {
    }
    ItemContext &context;
};

WebView::WebView(ItemContext &context, QWidget *parent)
    : ItemView(parent), d(std::make_unique<Private>(context))
{
}

WebView::~WebView() = default;

QWidget *WebView::toolbar() const { return nullptr; }

void WebView::configChanged() {}

bool WebView::isHeavy() const { return true; }

bool WebView::isLoaded() const { return false; }

void WebView::load() {}

void WebView::unload() {}

QUrl WebView::currentUrl() const { return {}; }

bool WebView::openRequest(QWebEngineNewWindowRequest &) { return false; }

void WebView::focusAddress() {}

PageArea *WebView::pageArea() const { return nullptr; }

QLineEdit *WebView::addressField() const { return nullptr; }

QAbstractButton *WebView::savePageButton() const { return nullptr; }

QAbstractButton *WebView::backToSavedButton() const { return nullptr; }

double WebView::zoom() const { return 1.0; }

bool sameAddress(const QUrl &a, const QUrl &b) { return a == b; }

QUrl typedAddress(const QString &) { return {}; }

} // namespace mirantepages
