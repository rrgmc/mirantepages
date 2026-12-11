#pragma once

#include "plugins/PluginSnapshot.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

class QWebEngineProfile;

namespace mirantepages {

// One off-the-record browser profile per plugin, made on first use, with the
// plugin's scheme handler and a request interceptor that blocks every request
// outside mirante-plugin://<id>/. Profiles live as long as the app. See
// docs/research/plugin-system.md#pluginprofiles and decision 0071.
class PluginProfiles : public QObject {
    Q_OBJECT
public:
    // snapshot: the snapshot to serve for a plugin id, null when it does not
    // run. main.cpp passes PluginLibrary::served().
    explicit PluginProfiles(std::function<PluginSnapshotPtr(const QString &id)> snapshot, QObject *parent = nullptr);
    ~PluginProfiles() override;

    // The profile of a plugin, made on first use.
    QWebEngineProfile *profile(const QString &pluginId);
    // The off-the-record profile of Inspect's developer tools pages, made
    // once. Never a plugin's, whose interceptor would block devtools://.
    QWebEngineProfile *devToolsProfile();
    // The user agent plugin pages send, which PluginNetwork sends too.
    QString userAgent() const;

    // The content of /_mirante/api.js for every plugin; by default the
    // resource :/plugin-api/api.js when it is compiled in.
    void setApiScript(const QByteArray &script);
    // The content of /_mirante/ui-1.css for every plugin; by default the
    // resource :/plugin-api/ui-1.css when it is compiled in.
    void setUiStyleSheet(const QByteArray &styleSheet);

signals:
    // The interceptor of pluginId's profile blocked a request for url. For
    // tests and debugging; the request is blocked either way.
    void requestBlocked(const QString &pluginId, const QUrl &url);

private:
    std::function<PluginSnapshotPtr(const QString &id)> m_snapshot;
    QHash<QString, QWebEngineProfile *> m_profiles;
    QWebEngineProfile *m_devTools = nullptr;
    QByteArray m_apiScript;
    QByteArray m_uiStyleSheet;
};

} // namespace mirantepages
