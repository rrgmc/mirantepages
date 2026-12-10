#include "web/PluginPage.h"

#include "web/PluginScheme.h"

#include <QUrl>
#include <QWebEngineDesktopMediaRequest>
#include <QWebEngineFileSystemAccessRequest>
#include <QWebEnginePermission>
#include <QWebEngineRegisterProtocolHandlerRequest>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineWebAuthUxRequest>
#include <QtDebug>

namespace mirantepages {

namespace {

const QString kWebRtcScriptName = QStringLiteral("mirantepages-plugin-webrtc");

// WebRTC's peer connections reach the network around the interceptor, and
// Qt has no setting to turn them off. Best effort: a page can get them back
// from a new frame's contentWindow. See
// docs/research/plugin-system.md#the-sandbox.
const QString kWebRtcScript = QStringLiteral(
    "(function () {\n"
    "  for (const name of ['RTCPeerConnection', 'webkitRTCPeerConnection', 'RTCDataChannel']) {\n"
    "    try { delete window[name]; } catch (e) {}\n"
    "  }\n"
    "})();\n");

} // namespace

PluginPage::PluginPage(QWebEngineProfile *profile, QString pluginId, bool logConsole, QObject *parent)
    : QWebEnginePage(profile, parent), m_pluginId(std::move(pluginId)), m_logConsole(logConsole)
{
    QWebEngineSettings *s = settings();
    s->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);
    s->setAttribute(QWebEngineSettings::NavigateOnDropEnabled, false);
    s->setAttribute(QWebEngineSettings::WebRTCPublicInterfacesOnly, true);
    // DnsPrefetchEnabled stays off, its default.

    QWebEngineScript webRtc;
    webRtc.setName(kWebRtcScriptName);
    webRtc.setSourceCode(kWebRtcScript);
    webRtc.setInjectionPoint(QWebEngineScript::DocumentCreation);
    webRtc.setWorldId(QWebEngineScript::MainWorld);
    webRtc.setRunsOnSubFrames(true);
    scripts().insert(webRtc);

    // Nothing is asked: a plugin gets no device, no notification and no
    // clipboard reading.
    connect(this, &QWebEnginePage::permissionRequested, this,
            [](QWebEnginePermission permission) { permission.deny(); });
    connect(this, &QWebEnginePage::fileSystemAccessRequested, this,
            [](QWebEngineFileSystemAccessRequest request) { request.reject(); });
    connect(this, &QWebEnginePage::desktopMediaRequested, this,
            [](const QWebEngineDesktopMediaRequest &request) { request.cancel(); });
    connect(this, &QWebEnginePage::webAuthUxRequested, this,
            [](QWebEngineWebAuthUxRequest *request) { request->cancel(); });
    connect(this, &QWebEnginePage::registerProtocolHandlerRequested, this,
            [](QWebEngineRegisterProtocolHandlerRequest request) { request.reject(); });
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
    (void)type;
    (void)isMainFrame;
    // Compared as parts, never as a text prefix. A refused link is not
    // opened elsewhere either: plugins open links through the API.
    return url.scheme() == QLatin1String(plugins::kScheme) && url.host() == m_pluginId;
}

QWebEnginePage *PluginPage::createWindow(WebWindowType type)
{
    (void)type;
    return nullptr;
}

void PluginPage::javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level, const QString &message, int lineNumber,
                                          const QString &sourceID)
{
    if (!m_logConsole)
        return;
    const char *levelName = "info";
    switch (level) {
    case InfoMessageLevel:
        break;
    case WarningMessageLevel:
        levelName = "warning";
        break;
    case ErrorMessageLevel:
        levelName = "error";
        break;
    }
    // Concatenated, since the message may hold "%1".
    qInfo().noquote() << QStringLiteral("Plugin ") + m_pluginId + QStringLiteral(" console ")
                             + QLatin1String(levelName) + QStringLiteral(": ") + message + QStringLiteral(" (")
                             + sourceID + QLatin1Char(':') + QString::number(lineNumber) + QLatin1Char(')');
}

} // namespace mirantepages
