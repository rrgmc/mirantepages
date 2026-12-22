#include "plugins/PluginManifest.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace mirantepages {

namespace {

constexpr qsizetype kMaxNameLength = 80;
constexpr qsizetype kMaxUrlLength = 2048;
constexpr qsizetype kMaxHosts = 32;

QString tr(const char *text) { return QCoreApplication::translate("Plugins", text); }

ManifestResult refuse(const QString &error) { return {std::nullopt, error}; }

QString missing(const QString &field) { return tr("The manifest has no \"%1\".").arg(field); }

QString notValid(const QString &field) { return tr("The manifest's \"%1\" is not valid.").arg(field); }

// ^[a-z0-9.-]+$ with at least one dot: a lower-case host name without a
// port, scheme, path or wildcard.
bool isHost(const QString &host)
{
    if (host.isEmpty() || !host.contains(u'.'))
        return false;
    for (QChar c : host) {
        const char16_t u = c.unicode();
        if (!((u >= u'a' && u <= u'z') || (u >= u'0' && u <= u'9') || u == u'.' || u == u'-'))
            return false;
    }
    return true;
}

bool isKnownPermission(const QString &permission)
{
    return permission == QLatin1String("fetch") || permission == QLatin1String("secrets")
        || permission == QLatin1String("tabs");
}

} // namespace

ManifestResult parseManifest(const QByteArray &json, const QSet<QString> &files, const PluginVersion &appVersion)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return refuse(tr("manifest.json is not a JSON object."));
    const QJsonObject object = document.object();

    PluginManifest manifest;
    manifest.raw = object;

    // First, since a newer format may change every other field.
    const QJsonValue manifestVersion = object.value(QLatin1String("manifestVersion"));
    if (manifestVersion.isUndefined())
        return refuse(missing(QStringLiteral("manifestVersion")));
    if (!manifestVersion.isDouble() || manifestVersion.toDouble() != 1.0)
        return refuse(tr("This plugin is made for a newer Mirante Pages."));
    manifest.manifestVersion = 1;

    const QJsonValue id = object.value(QLatin1String("id"));
    if (id.isUndefined())
        return refuse(missing(QStringLiteral("id")));
    if (!id.isString() || !isPluginId(id.toString()))
        return refuse(notValid(QStringLiteral("id")));
    manifest.id = id.toString();

    const QJsonValue name = object.value(QLatin1String("name"));
    if (name.isUndefined())
        return refuse(missing(QStringLiteral("name")));
    manifest.name = name.toString().trimmed();
    if (!name.isString() || manifest.name.isEmpty() || manifest.name.size() > kMaxNameLength)
        return refuse(notValid(QStringLiteral("name")));

    const QJsonValue version = object.value(QLatin1String("version"));
    if (version.isUndefined())
        return refuse(missing(QStringLiteral("version")));
    const std::optional<PluginVersion> parsedVersion =
        version.isString() ? PluginVersion::parse(version.toString()) : std::nullopt;
    if (!parsedVersion)
        return refuse(notValid(QStringLiteral("version")));
    manifest.version = *parsedVersion;

    const QJsonValue minAppVersion = object.value(QLatin1String("minAppVersion"));
    if (!minAppVersion.isUndefined()) {
        manifest.minAppVersion =
            minAppVersion.isString() ? PluginVersion::parse(minAppVersion.toString()) : std::nullopt;
        if (!manifest.minAppVersion)
            return refuse(notValid(QStringLiteral("minAppVersion")));
        if (*manifest.minAppVersion > appVersion)
            return refuse(tr("This plugin needs Mirante Pages %1 or later.").arg(manifest.minAppVersion->toString()));
    }

    const QJsonValue updateUrl = object.value(QLatin1String("updateUrl"));
    if (!updateUrl.isUndefined()) {
        const QString text = updateUrl.toString();
        const QUrl url(text, QUrl::StrictMode);
        if (!updateUrl.isString() || text.size() > kMaxUrlLength || !url.isValid()
            || url.scheme() != QLatin1String("https") || url.host().isEmpty())
            return refuse(notValid(QStringLiteral("updateUrl")));
        manifest.updateUrl = url;
    }

    const QJsonValue entry = object.value(QLatin1String("entry"));
    if (entry.isUndefined())
        return refuse(missing(QStringLiteral("entry")));
    manifest.entry = entry.toString();
    if (!entry.isString() || !manifest.entry.endsWith(QLatin1String(".html")))
        return refuse(notValid(QStringLiteral("entry")));
    if (!files.contains(manifest.entry))
        return refuse(tr("The manifest's entry %1 is not a file of the plugin.").arg(manifest.entry));

    const QJsonValue icon = object.value(QLatin1String("icon"));
    if (!icon.isUndefined()) {
        manifest.icon = icon.toString();
        if (!icon.isString()
            || !(manifest.icon.endsWith(QLatin1String(".svg")) || manifest.icon.endsWith(QLatin1String(".png"))))
            return refuse(notValid(QStringLiteral("icon")));
        if (!files.contains(manifest.icon))
            return refuse(tr("The manifest's icon %1 is not a file of the plugin.").arg(manifest.icon));
    }

    const QJsonValue hosts = object.value(QLatin1String("hosts"));
    if (!hosts.isUndefined()) {
        if (!hosts.isArray() || hosts.toArray().size() > kMaxHosts)
            return refuse(notValid(QStringLiteral("hosts")));
        for (const QJsonValue &host : hosts.toArray()) {
            if (!host.isString() || !isHost(host.toString()))
                return refuse(tr("The manifest's host %1 is not a plain lower-case host name.")
                                  .arg(host.isString() ? host.toString() : QStringLiteral("?")));
            manifest.hosts.append(host.toString());
        }
    }

    const QJsonValue permissions = object.value(QLatin1String("permissions"));
    if (!permissions.isUndefined()) {
        if (!permissions.isArray())
            return refuse(notValid(QStringLiteral("permissions")));
        for (const QJsonValue &permission : permissions.toArray()) {
            if (!permission.isString())
                return refuse(notValid(QStringLiteral("permissions")));
            if (!isKnownPermission(permission.toString()))
                return refuse(tr("The manifest asks for the unknown permission %1.").arg(permission.toString()));
            manifest.permissions.append(permission.toString());
        }
    }

    return {manifest, {}};
}

bool isPluginId(const QString &id)
{
    if (id.isEmpty() || id.size() > 64)
        return false;
    for (qsizetype i = 0; i < id.size(); ++i) {
        const char16_t u = id.at(i).unicode();
        const bool letterOrDigit = (u >= u'a' && u <= u'z') || (u >= u'0' && u <= u'9');
        if (!letterOrDigit && (i == 0 || u != u'-'))
            return false;
    }
    return true;
}

} // namespace mirantepages
