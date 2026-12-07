// Adapted from mirante-core src/core/DeviceSettings.h.
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <memory>

namespace mirantepages {

struct SidebarState {
    QStringList collapsed;   // groups and projects, which start expanded
    QStringList expanded;    // tasks and tab groups, which start collapsed
    bool showClosedTasks = false;
};

// The settings of this computer, never synced: kept in QSettings.
class DeviceSettings {
public:
    DeviceSettings();                                  // the app's QSettings
    explicit DeviceSettings(const QString &iniFile);   // tests
    ~DeviceSettings();

    QString lastWorkspace() const;
    void setLastWorkspace(const QString &dir);
    QStringList recentWorkspaces() const;              // most recent first, at most 10
    void addRecentWorkspace(const QString &dir);       // moves it first
    void removeRecentWorkspace(const QString &dir);
    void clearRecentWorkspaces();

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
    QByteArray splitterState() const;
    void setSplitterState(const QByteArray &state);

    // Per workspace, keyed by a hash of its cleaned path, as in Mirante.
    SidebarState sidebarState(const QString &workspaceDir) const;
    void setSidebarState(const QString &workspaceDir, const SidebarState &state);

    // The destination picker's recent tab groups, per workspace: ids, most
    // recent first, at most eight.
    QStringList recentDestinations(const QString &workspaceDir) const;
    void addRecentDestination(const QString &workspaceDir, const QString &tabGroupId);  // moves it first

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
