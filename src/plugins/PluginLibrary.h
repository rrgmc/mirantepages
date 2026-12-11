#pragma once

#include "core/Entities.h"
#include "plugins/PluginSnapshot.h"
#include "plugins/PluginVersion.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>
#include <vector>

namespace mirantepages {

class DeviceSettings;

// The state of one plugin on this computer. "Not installed" is not a state:
// find() gives nothing. See docs/research/plugin-system.md#pluginlibrary.
enum class PluginState { Runs, Refused, Duplicate, InsideWorkspace };

struct PluginEntry {
    QString id;                     // the manifest's, or the file or folder name when refused
    PluginState state = PluginState::Refused;
    PluginSnapshotPtr snapshot;     // the one that runs or would run
    PluginSnapshotPtr installed;    // the installed one, also when a debugging folder replaces it
    QList<PluginSnapshotPtr> duplicates;   // for Duplicate: every debugging folder of the id
};

// Why an entry does not run, for people: its snapshot's error for Refused,
// "Two debugging folders have this plugin's id." for Duplicate, and "This
// plugin's debugging folder is inside a workspace folder." for
// InsideWorkspace. Empty for Runs.
QString pluginStateReason(const PluginEntry &entry);

// A file to install, read and checked.
struct InstallCheck {
    enum class Action { Install, Update, Reinstall, Downgrade };
    PluginSnapshotPtr snapshot;                  // the file as read
    QString error;                               // for people; empty when it can be installed
    Action action = Action::Install;
    std::optional<PluginVersion> installedVersion;
};

// The plugins of this computer: the files installed in plugins.d and the
// debugging folders, their states, installing and uninstalling, and the
// open workspace's plugin list. See docs/plans/m7-plugins.md#pluginlibrary.
class PluginLibrary : public QObject {
    Q_OBJECT
public:
    // folder: <web data folder>/plugins.d, made when the first plugin is
    // installed. appVersion: this app's version, for minAppVersion.
    PluginLibrary(QString folder, DeviceSettings &settings, PluginVersion appVersion, QObject *parent = nullptr);
    ~PluginLibrary() override;

    // Off: drops every snapshot, so nothing runs, find() gives nothing and
    // workspaceUses() is empty; emits changed(). On: reads plugins.d on the
    // library's own threads, and the debugging folders. main.cpp calls it
    // with the setting at start, and Settings when the user changes it.
    void setEnabled(bool on);
    bool isEnabled() const;
    // Plugin developer mode, read from the device settings at start. Off,
    // the debugging folders are not read, so none runs, and
    // addDebugFolder() refuses; setDeveloperMode() keeps the choice in the
    // settings and emits changed(). See decision 0079.
    void setDeveloperMode(bool on);
    bool isDeveloperMode() const;

    std::vector<PluginEntry> all() const;   // sorted by name
    std::optional<PluginEntry> find(const QString &id) const;
    // The snapshot to serve for a new page load of id, or null when it does
    // not run. Debugging folders are read again, and checked against the
    // known workspaces, here; a changed one is stored and changed() emitted.
    PluginSnapshotPtr snapshotForLoad(const QString &id);
    // The snapshot snapshotForLoad() last gave out for id, else the one that
    // runs; null when it does not run. Never reads. The scheme handler serves
    // from it.
    PluginSnapshotPtr served(const QString &id) const;
    // Installed files are still being read after setEnabled(true).
    bool isReading() const;

    // Reads and checks a file to install, on the calling thread.
    InstallCheck check(const QString &file) const;
    // Writes checked.snapshot->bytes to plugins.d/<id>.mpplugin. An error for
    // people, empty on success. Emits changed(), then used().
    QString install(const InstallCheck &checked);
    // Removes the installed file. An error for people, empty on success.
    QString uninstall(const QString &id);

    QStringList debugFolders() const;
    // Adds a debugging folder to the device settings and reads it. Refuses,
    // with an error for people, while developer mode is off, a folder inside
    // a known workspace, or one already added.
    QString addDebugFolder(const QString &dir);
    void removeDebugFolder(const QString &dir);
    // The open workspace and the recent ones. MainWindow sets it when a
    // workspace opens and when the recent list changes.
    void setKnownWorkspaces(const QStringList &dirs);

    // The open workspace's plugin list. MainWindow sets it when a workspace
    // opens and whenever the workspace file changes.
    void setWorkspacePlugins(const std::vector<WorkspacePlugin> &plugins);
    enum class UseState { Installed, NotInstalled, Older };
    struct WorkspaceUse {
        WorkspacePlugin entry;
        UseState state = UseState::NotInstalled;
    };
    std::vector<WorkspaceUse> workspaceUses() const;   // in the list's order; empty while off
    // The workspace's version of id when newer than the one that runs here.
    std::optional<PluginVersion> newerInWorkspace(const QString &id) const;
    // Called by the bridge after a page of id saved data: emits used().
    void noteUsed(const QString &id);

    PluginVersion appVersion() const;

signals:
    // Any plugin's state or snapshot, the reading, or the workspace's list
    // changed. Views check whether their plugin is affected.
    void changed();
    // A version of id ran with the open workspace, after a data save or an
    // install. EntityActions raises the list's entry if it is newer.
    void used(const QString &id, const mirantepages::PluginSnapshotPtr &running);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
