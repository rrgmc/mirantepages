#include "web/PluginProfiles.h"

#include <QWebEngineProfile>

namespace mirantepages {

// Part C fills this in.

PluginProfiles::PluginProfiles(std::function<PluginSnapshotPtr(const QString &id)> snapshot, QObject *parent)
    : QObject(parent), m_snapshot(std::move(snapshot))
{
}

PluginProfiles::~PluginProfiles() = default;

QWebEngineProfile *PluginProfiles::profile(const QString &pluginId)
{
    QWebEngineProfile *&profile = m_profiles[pluginId];
    if (!profile)
        profile = new QWebEngineProfile(this);
    return profile;
}

QWebEngineProfile *PluginProfiles::devToolsProfile()
{
    if (!m_devTools)
        m_devTools = new QWebEngineProfile(this);
    return m_devTools;
}

void PluginProfiles::setApiScript(const QByteArray &script) { m_apiScript = script; }

} // namespace mirantepages
