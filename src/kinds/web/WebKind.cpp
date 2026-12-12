// The address checks are adapted from mirante-modules web/WebUrls.cpp.
#include "kinds/web/WebKind.h"

#include "kinds/ItemContext.h"
#include "kinds/web/BrowserOnlyView.h"
#include "kinds/web/WebView.h"

#include <QCoreApplication>

namespace mirantepages {

namespace {

// The text as a web page address: http or https with a host. An empty QUrl
// otherwise.
QUrl pageUrl(const QString &text)
{
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty())
        return {};
    if (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))
        return {};
    return url;
}

} // namespace

QString WebKind::id() const { return QStringLiteral("web"); }

QString WebKind::name() const { return QCoreApplication::translate("WebKind", "Web page"); }

QString WebKind::iconName() const { return QStringLiteral("page"); }

// The saved address. See docs/item-kinds.md#saved-address.
QString WebKind::address(const QJsonObject &config) const { return config.value(QStringLiteral("url")).toString(); }

bool WebKind::acceptsUrl(const QUrl &url) const { return !pageUrl(url.toString()).isEmpty(); }

// An address the kind does not accept gives {}.
QJsonObject WebKind::configFromUrl(const QUrl &url) const
{
    const QUrl page = pageUrl(url.toString());
    if (page.isEmpty())
        return {};
    return QJsonObject{{QStringLiteral("url"), page.toString()}};
}

QJsonObject WebKind::newConfig() const { return {}; }

// The host of the saved address, without "www.". Empty without a usable
// address.
QString WebKind::defaultTitle(const QJsonObject &config) const
{
    QString host = pageUrl(address(config)).host();
    if (host.startsWith(QLatin1String("www."), Qt::CaseInsensitive))
        host.remove(0, 4);
    return host;
}

bool WebKind::usesProfile() const { return true; }

bool WebKind::hasMobileVersion() const { return true; }

bool WebKind::hasNewerChrome() const { return true; }

bool WebKind::hasBrowserOnly() const { return true; }

bool WebKind::hasZoom() const { return true; }

bool WebKind::hasAutoRefresh() const { return true; }

// The view saves the address on request and the zoom, and follows them, the
// mobile version, the reported Chrome version and the automatic reload
// without being made again. A change of config.browserOnly makes it again.
// See docs/item-kinds.md#web-page.
QStringList WebKind::viewKeys() const
{
    return {QStringLiteral("url"), QStringLiteral("zoom"), QStringLiteral("mobile"), QStringLiteral("newerChrome"),
            QStringLiteral("refresh")};
}

// An item that opens only in the browser gets a light view without a page.
// A temporary tab always shows its page.
ItemView *WebKind::createView(ItemContext &context) const
{
    if (!context.isTemporary() && opensOnlyInBrowser(context.config()))
        return new BrowserOnlyView(context);
    return new WebView(context);
}

} // namespace mirantepages
