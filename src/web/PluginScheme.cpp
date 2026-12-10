#include "web/PluginScheme.h"

#include <QWebEngineUrlRequestJob>

namespace mirantepages {

// Part C fills this in.

namespace plugins {
void registerScheme() {}
QByteArray contentSecurityPolicy() { return {}; }
} // namespace plugins

PluginSchemeHandler::PluginSchemeHandler(QString pluginId, std::function<PluginSnapshotPtr()> snapshot,
                                         QObject *parent)
    : QWebEngineUrlSchemeHandler(parent), m_pluginId(std::move(pluginId)), m_snapshot(std::move(snapshot))
{
}

PluginSchemeHandler::~PluginSchemeHandler() = default;

void PluginSchemeHandler::setApiScript(const QByteArray &script) { m_apiScript = script; }

void PluginSchemeHandler::requestStarted(QWebEngineUrlRequestJob *job)
{
    job->fail(QWebEngineUrlRequestJob::UrlNotFound);
}

} // namespace mirantepages
