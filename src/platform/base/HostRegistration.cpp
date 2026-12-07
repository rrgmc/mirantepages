#include "platform/base/HostRegistration.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <QSettings>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#endif

namespace mirantepages::platform {

namespace {

const QString nameKey = QStringLiteral("name");
const QString descriptionKey = QStringLiteral("description");
const QString pathKey = QStringLiteral("path");
const QString typeKey = QStringLiteral("type");
const QString allowedOriginsKey = QStringLiteral("allowed_origins");

#ifdef Q_OS_WIN
// The default value of a registry key, as QSettings names it.
const QString defaultValueKey = QStringLiteral("Default");
const QString chromeHostsKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Google\\Chrome\\NativeMessagingHosts\\");
#endif

QString translate(const char *text) { return QCoreApplication::translate("HostRegistration", text); }

void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

// A path in one form, so two spellings of the same file compare equal.
QString comparablePath(const QString &path)
{
    QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
#ifdef Q_OS_WIN
    clean = clean.toLower();
#endif
    return clean;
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

#ifdef Q_OS_WIN
// The key's path under HKEY_CURRENT_USER, or empty for a key elsewhere.
std::wstring currentUserSubKey(const QString &key)
{
    const QString prefix = QStringLiteral("HKEY_CURRENT_USER\\");
    if (!key.startsWith(prefix, Qt::CaseInsensitive))
        return {};
    return key.mid(prefix.size()).toStdWString();
}

// The key's default value, or empty when the key or the value is missing.
// It uses the registry functions, not QSettings, which would make the key
// when it opens a missing one.
QString readDefaultValue(const QString &key)
{
    const std::wstring subKey = currentUserSubKey(key);
    if (subKey.empty())
        return {};
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, subKey.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS
        || size < sizeof(wchar_t))
        return {};
    std::wstring value(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, subKey.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, value.data(), &size)
        != ERROR_SUCCESS)
        return {};
    value.resize(size / sizeof(wchar_t));
    while (!value.empty() && value.back() == L'\0')
        value.pop_back();
    return QString::fromStdWString(value);
}

// Deletes the key, which holds no subkeys. A missing key is a success.
bool deleteKey(const QString &key)
{
    const std::wstring subKey = currentUserSubKey(key);
    if (subKey.empty())
        return false;
    const LSTATUS status = RegDeleteKeyW(HKEY_CURRENT_USER, subKey.c_str());
    return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
}
#endif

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

QString HostRegistration::registryKey() const
{
#ifdef Q_OS_WIN
    return m_registryKey.isEmpty() ? chromeHostsKey + m_hostName : m_registryKey;
#else
    return {};
#endif
}

// The manifest that Chrome would read: on Windows the file the registry key
// names, elsewhere the file in the manifest folder.
static QString foundManifestPath(const HostRegistration &registration)
{
#ifdef Q_OS_WIN
    return readDefaultValue(registration.registryKey());
#else
    return registration.manifestPath();
#endif
}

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
#ifdef Q_OS_WIN
    QSettings key(registryKey(), QSettings::NativeFormat);
    key.setValue(defaultValueKey, QDir::toNativeSeparators(manifestPath()));
    key.sync();
    if (key.status() != QSettings::NoError) {
        setError(error, translate("Cannot write the registry key %1.").arg(registryKey()));
        return false;
    }
#endif
    return true;
}

bool HostRegistration::unregisterHost(QString *error) const
{
#ifdef Q_OS_WIN
    if (!deleteKey(registryKey())) {
        setError(error, translate("Cannot remove the registry key %1.").arg(registryKey()));
        return false;
    }
#endif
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

QString HostRegistration::defaultManifestFolder()
{
#if defined(Q_OS_MACOS)
    return QDir::homePath() + QStringLiteral("/Library/Application Support/Google/Chrome/NativeMessagingHosts");
#elif defined(Q_OS_WIN)
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/NativeMessagingHosts");
#else
    // Chrome keeps its folder under XDG_CONFIG_HOME, ~/.config by default.
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/google-chrome/NativeMessagingHosts");
#endif
}

} // namespace mirantepages::platform
