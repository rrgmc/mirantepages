#include "platform/base/HostRegistration.h"

#include "platform/base/HostRegistrationSystem.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace mirantepages::platform {

using hostregistration::setError;
using hostregistration::translate;

namespace {

const QString nameKey = QStringLiteral("name");
const QString descriptionKey = QStringLiteral("description");
const QString pathKey = QStringLiteral("path");
const QString typeKey = QStringLiteral("type");
const QString allowedOriginsKey = QStringLiteral("allowed_origins");

// A path in one form, so two spellings of the same file compare equal.
QString comparablePath(const QString &path)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    return hostregistration::pathsIgnoreCase() ? clean.toLower() : clean;
}

// The manifest in the file, or an empty object when it is missing or not
// a JSON object.
QJsonObject readManifest(const QString &path, bool *found)
{
    *found = false;
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
        return {};
    *found = true;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    return parseError.error == QJsonParseError::NoError && document.isObject() ? document.object() : QJsonObject();
}

QString foundManifestPath(const HostRegistration &registration)
{
    return hostregistration::foundManifestPath(registration.registryKey(), registration.manifestPath());
}

} // namespace

HostRegistration::HostRegistration(const QString &hostName, const QString &extensionId, const QString &hostExecutable)
    : m_hostName(hostName), m_extensionId(extensionId), m_hostExecutable(hostExecutable)
{
}

void HostRegistration::setManifestFolder(const QString &folder) { m_manifestFolder = folder; }

void HostRegistration::setRegistryKey(const QString &key) { m_registryKey = key; }

QString HostRegistration::hostName() const { return m_hostName; }

QString HostRegistration::hostExecutable() const { return m_hostExecutable; }

QString HostRegistration::manifestFolder() const
{
    return m_manifestFolder.isEmpty() ? defaultManifestFolder() : m_manifestFolder;
}

QString HostRegistration::manifestPath() const
{
    return manifestFolder() + QLatin1Char('/') + m_hostName + QStringLiteral(".json");
}

QString HostRegistration::registryKey() const { return hostregistration::registryKey(m_registryKey, m_hostName); }

HostRegistration::State HostRegistration::state() const
{
    if (m_hostExecutable.isEmpty() || !QFileInfo(m_hostExecutable).isFile())
        return State::NoHost;
    bool found = false;
    const QJsonObject object = readManifest(foundManifestPath(*this), &found);
    if (!found)
        return State::NotRegistered;
    const QString path = object.value(pathKey).toString();
    const QJsonArray origins = object.value(allowedOriginsKey).toArray();
    const QString origin = QStringLiteral("chrome-extension://%1/").arg(m_extensionId);
    if (!path.isEmpty() && comparablePath(path) == comparablePath(m_hostExecutable) && origins.contains(origin))
        return State::Registered;
    return State::OtherPath;
}

QString HostRegistration::registeredPath() const
{
    bool found = false;
    return readManifest(foundManifestPath(*this), &found).value(pathKey).toString();
}

bool HostRegistration::registerHost(QString *error) const
{
    if (m_hostExecutable.isEmpty() || !QFileInfo(m_hostExecutable).isFile()) {
        setError(error, translate("The helper program %1 is missing.")
                            .arg(QDir::toNativeSeparators(m_hostExecutable)));
        return false;
    }
    const QString folder = manifestFolder();
    if (!QDir().mkpath(folder)) {
        setError(error, translate("Cannot make the folder %1.").arg(QDir::toNativeSeparators(folder)));
        return false;
    }
    QSaveFile file(manifestPath());
    if (!file.open(QIODevice::WriteOnly)
        || file.write(QJsonDocument(manifest()).toJson(QJsonDocument::Indented)) < 0 || !file.commit()) {
        setError(error, translate("Cannot write %1: %2")
                            .arg(QDir::toNativeSeparators(manifestPath()), file.errorString()));
        return false;
    }
    return hostregistration::writeRegistryKey(registryKey(), manifestPath(), error);
}

bool HostRegistration::unregisterHost(QString *error) const
{
    if (!hostregistration::deleteRegistryKey(registryKey(), error))
        return false;
    const QString path = manifestPath();
    if (QFileInfo::exists(path) && !QFile::remove(path)) {
        setError(error, translate("Cannot remove %1.").arg(QDir::toNativeSeparators(path)));
        return false;
    }
    return true;
}

QJsonObject HostRegistration::manifest() const
{
    QJsonObject object;
    object.insert(nameKey, m_hostName);
    object.insert(descriptionKey, QStringLiteral("Mirante Pages"));
    object.insert(pathKey, QDir::toNativeSeparators(m_hostExecutable));
    object.insert(typeKey, QStringLiteral("stdio"));
    object.insert(allowedOriginsKey, QJsonArray{QStringLiteral("chrome-extension://%1/").arg(m_extensionId)});
    return object;
}

QString HostRegistration::defaultManifestFolder() { return hostregistration::defaultManifestFolder(); }

} // namespace mirantepages::platform
