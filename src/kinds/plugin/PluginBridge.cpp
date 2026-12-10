#include "kinds/plugin/PluginBridge.h"

#include "kinds/ItemContext.h"

namespace mirantepages {

// Part D fills this in.

PluginBridge::PluginBridge(ItemContext &context, PluginSnapshotPtr running, PluginLibrary *library, QObject *parent)
    : QObject(parent), m_context(context), m_running(std::move(running)), m_library(library)
{
}

PluginBridge::~PluginBridge() = default;

QJsonObject PluginBridge::info() const { return m_info; }

void PluginBridge::call(int id, const QString &method, const QJsonObject &args)
{
    (void)method;
    (void)args;
    emit reply(id, {{QStringLiteral("ok"), false}, {QStringLiteral("code"), QStringLiteral("unknownMethod")}});
}

void PluginBridge::configChanged() {}

} // namespace mirantepages
