#pragma once

#include <QJsonObject>
#include <QString>

namespace mirantepages::platform {

// The native messaging host's manifest, which tells Chrome where
// mirantepages-host is and which extension may start it. On macOS and Linux
// it is a file in Chrome's NativeMessagingHosts folder; on Windows it is a
// file anywhere, named by a registry key. See
// docs/browser-extension.md#installing-the-host and
// docs/plans/m4-browser-extension.md#hostregistration.
class HostRegistration {
public:
    enum class State {
        NoHost,          // the host executable is missing, so nothing can be registered
        NotRegistered,   // no manifest (on Windows, also no registry key)
        Registered,      // the manifest names this host and the extension
        OtherPath,       // a manifest that names another host, or not the extension
    };

    // hostName is "com.rrgmc.mirantepages", extensionId the extension's id,
    // hostExecutable the absolute path of mirantepages-host.
    HostRegistration(const QString &hostName, const QString &extensionId, const QString &hostExecutable);

    // Tests: the folder of the manifest instead of the system's.
    void setManifestFolder(const QString &folder);
    // Tests, on Windows: the registry key instead of Chrome's, as a full
    // QSettings::NativeFormat path such as
    // "HKEY_CURRENT_USER\\Software\\rrgmc-mirantepages-tests\\<name>".
    void setRegistryKey(const QString &key);

    QString hostName() const;
    QString hostExecutable() const;
    QString manifestFolder() const;   // the one set, else defaultManifestFolder()
    QString manifestPath() const;     // <folder>/<host name>.json
    QString registryKey() const;      // Windows only; empty elsewhere

    State state() const;
    // The "path" of the manifest that is found, or empty without one.
    QString registeredPath() const;

    // Writes the manifest, making its folder, and on Windows the registry
    // key. On failure returns false and sets *error to a text for people.
    bool registerHost(QString *error = nullptr) const;
    // Removes the manifest and on Windows the key. Nothing to remove is a
    // success.
    bool unregisterHost(QString *error = nullptr) const;

    // The manifest this registration writes.
    QJsonObject manifest() const;

    // macOS: ~/Library/Application Support/Google/Chrome/NativeMessagingHosts.
    // Linux: ~/.config/google-chrome/NativeMessagingHosts. Windows:
    // NativeMessagingHosts in the app's local data folder.
    static QString defaultManifestFolder();

private:
    QString m_hostName;
    QString m_extensionId;
    QString m_hostExecutable;
    QString m_manifestFolder;
    QString m_registryKey;
};

} // namespace mirantepages::platform
