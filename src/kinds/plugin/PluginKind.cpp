#include "kinds/plugin/PluginKind.h"

#include "kinds/plugin/PluginView.h"
#include "plugins/PluginLibrary.h"

#include <QCoreApplication>
#include <QPixmap>

namespace mirantepages {

namespace {

const QString kPlugin = QStringLiteral("plugin");

// The manifest icon, decoded here since mp_plugins links only Qt Core. A
// null icon, which the menus replace with the kind's line icon, when it
// does not decode.
QIcon pluginIcon(const PluginSnapshot &snapshot)
{
    if (snapshot.iconData.isEmpty())
        return {};
    QPixmap pixmap;
    if (!pixmap.loadFromData(snapshot.iconData))
        return {};
    return QIcon(pixmap);
}

} // namespace

PluginKind::PluginKind(PluginServices services) : m_services(std::move(services)) {}

PluginKind::~PluginKind() = default;

QString PluginKind::name() const { return QCoreApplication::translate("PluginKind", "Plugin"); }

QString PluginKind::defaultTitle(const QJsonObject &config) const
{
    const QString id = config.value(kPlugin).toString();
    if (m_services.library) {
        if (const std::optional<PluginEntry> entry = m_services.library->find(id);
            entry && entry->snapshot && entry->snapshot->error.isEmpty() && !entry->snapshot->manifest.name.isEmpty())
            return entry->snapshot->manifest.name;
    }
    return id;
}

QStringList PluginKind::viewKeys() const { return {QStringLiteral("data"), QStringLiteral("pluginVersion")}; }

std::vector<NewItemChoice> PluginKind::newItemChoices() const
{
    std::vector<NewItemChoice> choices;
    PluginLibrary *library = m_services.library;
    if (!library || !library->isEnabled())
        return choices;
    // all() is sorted by name, so the menus are too.
    for (const PluginEntry &entry : library->all()) {
        if (entry.state != PluginState::Runs || !entry.snapshot)
            continue;
        const PluginManifest &manifest = entry.snapshot->manifest;
        choices.push_back(NewItemChoice{id(), manifest.name, pluginIcon(*entry.snapshot),
                                        QJsonObject{{kPlugin, entry.id}}, manifest.name});
    }
    return choices;
}

ItemView *PluginKind::createView(ItemContext &context) const { return new PluginView(context, m_services); }

} // namespace mirantepages
