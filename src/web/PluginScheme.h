#pragma once

#include "plugins/PluginSnapshot.h"

#include <QByteArray>
#include <QString>
#include <QWebEngineUrlSchemeHandler>

#include <functional>

class QWebEngineUrlRequestJob;

namespace mirantepages {

namespace plugins {
inline constexpr char kScheme[] = "mirante-plugin";
// Registers the scheme mirante-plugin. main() calls it before making
// QApplication, as QWebEngineUrlScheme requires; tests through
// MP_PLUGIN_TEST_MAIN.
void registerScheme();
// The content security policy of every reply. See
// docs/research/plugin-system.md#the-sandbox.
QByteArray contentSecurityPolicy();
} // namespace plugins

// Serves one plugin's files from its snapshot, under
// mirante-plugin://<id>/<path>, and the API's scripts under /_mirante/. A
// path is only a key into the snapshot's files, never a path on disk. Every
// reply carries the content security policy. See
// docs/research/plugin-system.md#pluginscheme.
class PluginSchemeHandler : public QWebEngineUrlSchemeHandler {
    Q_OBJECT
public:
    // snapshot: the snapshot to serve now, null when the plugin does not run.
    PluginSchemeHandler(QString pluginId, std::function<PluginSnapshotPtr()> snapshot, QObject *parent = nullptr);
    ~PluginSchemeHandler() override;

    // The content of /_mirante/api.js. PluginProfiles sets it from the
    // resource :/plugin-api/api.js, which mp_kinds holds.
    void setApiScript(const QByteArray &script);

    void requestStarted(QWebEngineUrlRequestJob *job) override;

private:
    QString m_pluginId;
    std::function<PluginSnapshotPtr()> m_snapshot;
    QByteArray m_apiScript;
};

} // namespace mirantepages
