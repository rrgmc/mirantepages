#include "bridge/BrowserOpener.h"

#include "bridge/ExtensionLink.h"

#include <QDesktopServices>

namespace mirantepages {

namespace {

bool openWithSystem(const QUrl &url) { return QDesktopServices::openUrl(url); }

} // namespace

BrowserOpener::BrowserOpener(QObject *parent)
    : QObject(parent)
    , m_handler(openWithSystem)
{
}

BrowserOpener::~BrowserOpener() = default;

int BrowserOpener::open(const QList<QUrl> &urls, const QString &tabGroupName, const QString &colour, Target target)
{
    const QList<QUrl> addresses = openable(urls);
    if (target == Target::Chrome) {
        if (!chromeAvailable())
            return 0;
        if (!addresses.isEmpty())
            m_extension->openTabs(addresses, tabGroupName, colour);
        return int(addresses.size());
    }
    int opened = 0;
    for (const QUrl &url : addresses) {
        if (m_handler(url))
            ++opened;
    }
    return opened;
}

bool BrowserOpener::chromeAvailable() const { return m_extension && m_extension->extensionConnected(); }

QString BrowserOpener::actionText() const { return tr("Open in Browser"); }

QString BrowserOpener::chromeActionText() const { return tr("Open in Chrome"); }

void BrowserOpener::setExtension(ExtensionLink *link) { m_extension = link; }

void BrowserOpener::setUrlHandler(std::function<bool(const QUrl &)> handler)
{
    m_handler = handler ? std::move(handler) : std::function<bool(const QUrl &)>(openWithSystem);
}

QList<QUrl> BrowserOpener::openable(const QList<QUrl> &urls)
{
    QList<QUrl> result;
    for (const QUrl &url : urls) {
        const QString scheme = url.scheme().toLower();
        if (url.isValid() && !url.host().isEmpty()
            && (scheme == QLatin1String("http") || scheme == QLatin1String("https")))
            result.append(url);
    }
    return result;
}

} // namespace mirantepages
