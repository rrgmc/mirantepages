#include "bridge/BrowserOpener.h"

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

int BrowserOpener::open(const QList<QUrl> &urls, const QString &, const QString &)
{
    // The tab group's name and colour are for the extension, in M4.
    int opened = 0;
    for (const QUrl &url : openable(urls)) {
        if (m_handler(url))
            ++opened;
    }
    return opened;
}

QString BrowserOpener::actionText() const { return tr("Open in Browser"); }

// T0 stub: task T2 sends through the extension.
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
