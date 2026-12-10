#pragma once

#include <QDialog>
#include <QString>
#include <QUrl>

#include <functional>
#include <memory>

namespace mirantepages {

class EntityActions;
class PluginLibrary;

// The plugins of this computer: Install Plugin…, Get New Version,
// Uninstall, Show in Folder and Pack…, the debugging folders, and the
// section "Used by this workspace". It follows the library's changed(), and
// closes when plugins are turned off. See
// docs/research/plugin-system.md#pluginsdialog.
//
// File choosers, questions, messages and the install dialog can be
// replaced, so tests run without a person.
class PluginsDialog : public QDialog {
    Q_OBJECT
public:
    // actions may be null, as in tests: then Remove from Workspace is
    // hidden. openUntrustedUrl opens a workspace entry's updateUrl after
    // asking; null opens nothing.
    PluginsDialog(PluginLibrary &library, EntityActions *actions, std::function<void(const QUrl &)> openUntrustedUrl,
                  QWidget *parent = nullptr);
    ~PluginsDialog() override;

    // Replaceable for tests. Each default shows the system's dialog; an
    // empty answer cancels.
    void setChooseFile(std::function<QString()> choose);                     // Install Plugin…
    void setChooseFolder(std::function<QString()> choose);                   // Add Debugging Folder…
    void setChooseTarget(std::function<QString(const QString &suggested)> choose);   // Pack…
    void setConfirm(std::function<bool(const QString &question)> confirm);   // Uninstall
    void setInform(std::function<void(const QString &text)> inform);         // errors and results
    // Runs the install dialog; the default calls exec().
    void setExec(std::function<bool(QDialog &dialog)> exec);
    // Opens an installed plugin's updateUrl, which the user installed, and
    // a folder for Show in Folder. The default asks the system.
    void setUrlOpener(std::function<void(const QUrl &url)> open);

    // The commands, for tests. Each acts on the plugin or folder given, as
    // its button does on the selected row.
    void installPlugin();
    void addDebugFolder();
    void removeDebugFolder(const QString &dir);
    void uninstall(const QString &id);
    void pack(const QString &dir);
    void showInFolder(const QString &path);
    void getNewVersion(const QString &id);            // a plugin of this computer
    void getWorkspaceVersion(const QString &id);      // an entry of the workspace's list
    void removeFromWorkspace(const QString &id);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
