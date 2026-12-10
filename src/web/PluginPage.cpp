#include "web/PluginPage.h"

#include "web/PluginScheme.h"

#include <QUrl>

namespace mirantepages {

// Part C fills this in.

PluginPage::PluginPage(QWebEngineProfile *profile, QString pluginId, bool logConsole, QObject *parent)
    : QWebEnginePage(profile, parent), m_pluginId(std::move(pluginId)), m_logConsole(logConsole)
{
}

PluginPage::~PluginPage() = default;

QUrl PluginPage::entryUrl() const
{
    QUrl url;
    url.setScheme(QString::fromLatin1(plugins::kScheme));
    url.setHost(m_pluginId);
    url.setPath(QStringLiteral("/"));
    return url;
}

bool PluginPage::acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame)
{
    (void)url;
    (void)type;
    (void)isMainFrame;
    return false;
}

QWebEnginePage *PluginPage::createWindow(WebWindowType type)
{
    (void)type;
    return nullptr;
}

void PluginPage::javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level, const QString &message, int lineNumber,
                                          const QString &sourceID)
{
    (void)level;
    (void)message;
    (void)lineNumber;
    (void)sourceID;
}

} // namespace mirantepages
