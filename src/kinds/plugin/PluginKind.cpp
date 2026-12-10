#include "kinds/plugin/PluginKind.h"

#include "kinds/plugin/PluginView.h"

#include <QCoreApplication>

namespace mirantepages {

// Part D fills this in.

PluginKind::PluginKind(PluginServices services) : m_services(std::move(services)) {}

PluginKind::~PluginKind() = default;

QString PluginKind::name() const { return QCoreApplication::translate("PluginKind", "Plugin"); }

QString PluginKind::defaultTitle(const QJsonObject &config) const
{
    return config.value(QStringLiteral("plugin")).toString();
}

QStringList PluginKind::viewKeys() const { return {QStringLiteral("data"), QStringLiteral("pluginVersion")}; }

std::vector<NewItemChoice> PluginKind::newItemChoices() const { return {}; }

ItemView *PluginKind::createView(ItemContext &context) const { return new PluginView(context, m_services); }

} // namespace mirantepages
