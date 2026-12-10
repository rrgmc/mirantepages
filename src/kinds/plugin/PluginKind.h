#pragma once

#include "kinds/ItemKind.h"
#include "kinds/plugin/PluginServices.h"

namespace mirantepages {

// The plugin kind: an item that shows a plugin's page. Its config is
// {"plugin": id, "pluginVersion": version, "data": {…}}. See
// docs/research/plugin-system.md#the-plugin-item-kind and decision 0067.
class PluginKind : public ItemKind {
public:
    // Keeps a copy of services, since main.cpp passes a temporary.
    explicit PluginKind(PluginServices services);
    ~PluginKind() override;

    QString id() const override { return QStringLiteral("plugin"); }
    QString name() const override;   // "Plugin", through tr()
    QString iconName() const override { return QStringLiteral("plugin"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }   // not offered: see newItemChoices()
    QString defaultTitle(const QJsonObject &config) const override;   // the plugin's name, else its id
    QStringList viewKeys() const override;   // data, pluginVersion
    // One entry per plugin that runs here, by name and icon; none while
    // plugins are off or without a library.
    std::vector<NewItemChoice> newItemChoices() const override;
    ItemView *createView(ItemContext &context) const override;

    const PluginServices &services() const { return m_services; }

private:
    PluginServices m_services;
};

} // namespace mirantepages
