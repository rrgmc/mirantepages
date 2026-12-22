#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace mirantepages {

class DeviceSettings;
class SecretStore;

// The answer to one secrets call: a value, or an API error code.
struct SecretAnswer {
    QString code, message;          // empty code on success
    std::optional<QString> value;   // get: the value, or nullopt for none
};

// The secrets of plugin pages: checked, indexed by name in device settings,
// kept in a SecretStore under "<secrets id>/<workspace key>/<plugin id>/<name>".
// Names are not case-sensitive: the index and the key keep the lower case.
// One store job at a time, in the order asked. See
// docs/plans/m8-plugins-network.md#pluginsecrets and decision 0074.
class PluginSecrets : public QObject {
    Q_OBJECT
public:
    // Limits of the API.
    static constexpr int kMaxValueBytes = 16384;   // UTF-8
    static constexpr int kMaxNames = 32;           // per plugin and workspace

    // The id under which PluginAccounts keeps the tokens of accounts. No
    // plugin can have it, since a plugin's id starts with a letter or digit,
    // and pluginsWithSecrets() leaves it out.
    static QString accountsOwner() { return QStringLiteral("_accounts"); }

    PluginSecrets(SecretStore &store, DeviceSettings &settings, QObject *parent = nullptr);
    ~PluginSecrets() override;

    // The open workspace's id; empty when none is open. MainWindow sets it.
    void setWorkspace(const QString &workspaceId);
    QString workspace() const;

    // done is called once, later, unless owner is destroyed first. A job
    // already started still finishes, so the index stays right. owner may
    // be null: then done is always called.
    void get(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
             std::function<void(const SecretAnswer &)> done);
    void set(const QString &workspaceId, const QString &pluginId, const QString &name, const QString &value,
             QObject *owner, std::function<void(const SecretAnswer &)> done);
    void remove(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
                std::function<void(const SecretAnswer &)> done);

    // From the index, without asking the store.
    bool hasSecrets(const QString &pluginId) const;   // in any workspace
    QStringList pluginsWithSecrets() const;           // sorted
    // Removes every secret of pluginId in every workspace. done gets an
    // error for people, empty on success.
    void forget(const QString &pluginId, QObject *owner, std::function<void(const QString &error)> done);

signals:
    void changed();   // the index changed

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
