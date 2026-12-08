// Windows: Chrome finds a host's manifest through a registry key.
#include "platform/base/HostRegistrationSystem.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// The registry functions that the key is read and deleted with.
#pragma comment(lib, "advapi32")

#include <string>

namespace mirantepages::platform::hostregistration {

namespace {

// The default value of a registry key, as QSettings names it.
const QString defaultValueKey = QStringLiteral("Default");
const QString chromeHostsKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Google\\Chrome\\NativeMessagingHosts\\");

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

} // namespace

bool pathsIgnoreCase() { return true; }

QString registryKey(const QString &setKey, const QString &hostName)
{
    return setKey.isEmpty() ? chromeHostsKey + hostName : setKey;
}

QString foundManifestPath(const QString &registryKey, const QString &) { return readDefaultValue(registryKey); }

bool writeRegistryKey(const QString &registryKey, const QString &manifestPath, QString *error)
{
    QSettings key(registryKey, QSettings::NativeFormat);
    key.setValue(defaultValueKey, QDir::toNativeSeparators(manifestPath));
    key.sync();
    if (key.status() != QSettings::NoError) {
        setError(error, translate("Cannot write the registry key %1.").arg(registryKey));
        return false;
    }
    return true;
}

bool deleteRegistryKey(const QString &registryKey, QString *error)
{
    if (!deleteKey(registryKey)) {
        setError(error, translate("Cannot remove the registry key %1.").arg(registryKey));
        return false;
    }
    return true;
}

QString defaultManifestFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/NativeMessagingHosts");
}

} // namespace mirantepages::platform::hostregistration
