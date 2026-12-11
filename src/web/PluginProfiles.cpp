#include "web/PluginProfiles.h"

#include "web/PluginScheme.h"
#include "web/ProfileManager.h"

#include <QFile>
#include <QWebEngineDownloadRequest>
#include <QWebEngineProfile>
#include <QWebEngineUrlRequestInfo>
#include <QWebEngineUrlRequestInterceptor>

namespace mirantepages {

namespace {

// Compiled into mp_kinds, so they are missing in mp_web's own tests.
const QString kApiResource = QStringLiteral(":/plugin-api/api.js");
const QString kUiResource = QStringLiteral(":/plugin-api/ui-1.css");

QByteArray readResource(const QString &name)
{
    QFile file(name);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

// Blocks every request outside mirante-plugin://<id>/, WebSocket
// connections included. data: and blob: addresses never reach it; the
// content security policy limits those. In Qt 6 it runs on the main
// thread, so it may emit signals of the profiles.
class PluginInterceptor : public QWebEngineUrlRequestInterceptor {
public:
    PluginInterceptor(QString pluginId, PluginProfiles *profiles, QObject *parent)
        : QWebEngineUrlRequestInterceptor(parent), m_pluginId(std::move(pluginId)), m_profiles(profiles)
    {
    }

    void interceptRequest(QWebEngineUrlRequestInfo &info) override
    {
        const QUrl url = info.requestUrl();
        // Compared as parts, never as text, so "<id>.example" or
        // "<id>@example" is another host.
        if (url.scheme() == QLatin1String(plugins::kScheme) && url.host() == m_pluginId)
            return;
        info.block(true);
        emit m_profiles->requestBlocked(m_pluginId, url);
    }

private:
    QString m_pluginId;
    PluginProfiles *m_profiles;
};

} // namespace

PluginProfiles::PluginProfiles(std::function<PluginSnapshotPtr(const QString &id)> snapshot, QObject *parent)
    : QObject(parent),
      m_snapshot(std::move(snapshot)),
      m_apiScript(readResource(kApiResource)),
      m_uiStyleSheet(readResource(kUiResource))
{
}

PluginProfiles::~PluginProfiles()
{
    // Before m_snapshot goes, since the handlers call it.
    qDeleteAll(m_profiles);
    m_profiles.clear();
    delete m_devTools;
}

QString PluginProfiles::userAgent() const
{
    // An off-the-record profile starts with the default profile's agent.
    return cleanUserAgent(QWebEngineProfile::defaultProfile()->httpUserAgent());
}

QWebEngineProfile *PluginProfiles::profile(const QString &pluginId)
{
    QWebEngineProfile *&profile = m_profiles[pluginId];
    if (profile)
        return profile;

    // Without a storage name, the profile is off the record: it shares
    // nothing with the login profiles or other plugins, and keeps nothing.
    profile = new QWebEngineProfile(this);
    profile->setHttpCacheType(QWebEngineProfile::NoCache);
    profile->setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
    profile->setHttpUserAgent(cleanUserAgent(profile->httpUserAgent()));

    auto *handler = new PluginSchemeHandler(
        pluginId, [this, pluginId] { return m_snapshot ? m_snapshot(pluginId) : nullptr; }, profile);
    handler->setApiScript(m_apiScript);
    handler->setUiStyleSheet(m_uiStyleSheet);
    profile->installUrlSchemeHandler(QByteArray(plugins::kScheme), handler);
    profile->setUrlRequestInterceptor(new PluginInterceptor(pluginId, this, profile));

    // A plugin saves nothing to disk: a download that is not accepted is
    // cancelled, and this cancels it at once.
    connect(profile, &QWebEngineProfile::downloadRequested, this,
            [](QWebEngineDownloadRequest *download) { download->cancel(); });
    return profile;
}

QWebEngineProfile *PluginProfiles::devToolsProfile()
{
    // Off the record and without the interceptor, which would block
    // devtools://.
    if (!m_devTools)
        m_devTools = new QWebEngineProfile(this);
    return m_devTools;
}

void PluginProfiles::setApiScript(const QByteArray &script)
{
    m_apiScript = script;
    for (QWebEngineProfile *profile : std::as_const(m_profiles)) {
        if (auto *handler = profile->findChild<PluginSchemeHandler *>(QString(), Qt::FindDirectChildrenOnly))
            handler->setApiScript(script);
    }
}

void PluginProfiles::setUiStyleSheet(const QByteArray &styleSheet)
{
    m_uiStyleSheet = styleSheet;
    for (QWebEngineProfile *profile : std::as_const(m_profiles)) {
        if (auto *handler = profile->findChild<PluginSchemeHandler *>(QString(), Qt::FindDirectChildrenOnly))
            handler->setUiStyleSheet(styleSheet);
    }
}

} // namespace mirantepages
