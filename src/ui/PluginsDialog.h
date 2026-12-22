#pragma once

#include <QDialog>
#include <QString>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

namespace mirantepages {

class EntityActions;
class PluginAccounts;
class PluginLibrary;
class PluginSecrets;

// The plugins of this computer: Install Plugin…, Get New Version,
// Uninstall, Forget Secrets, Show in Folder and Pack…, the debugging
// folders, and the section "Used by this workspace". Plugins that are not
// installed but keep secrets have rows too, so their secrets can be
// forgotten. It follows the library's and the secrets' changed(), and closes
// when plugins are turned off. See
// docs/research/plugin-system.md#pluginsdialog and
// docs/plans/m8-plugins-network.md#pluginsdialog.
//
// File choosers, questions, messages and the install dialog can be
// replaced, so tests run without a person.
class PluginsDialog : public QDialog {
    Q_OBJECT
public:
    // secrets may be null, as in tests: then Forget Secrets… is hidden and
    // Uninstall never offers to forget. actions may be null, as in tests:
    // then Remove from Workspace is hidden. openUntrustedUrl opens a
    // workspace entry's updateUrl after asking; null opens nothing.
    PluginsDialog(PluginLibrary &library, PluginSecrets *secrets, EntityActions *actions,
                  std::function<void(const QUrl &)> openUntrustedUrl, QWidget *parent = nullptr);
    ~PluginsDialog() override;

    // The accounts that plugins share, for Accounts…, which is hidden
    // without them.
    void setAccounts(PluginAccounts *accounts);

    // Replaceable for tests. Each default shows the system's dialog; an
    // empty answer cancels.
    void setChooseFile(std::function<QString()> choose);                     // Install Plugin…
    void setChooseFolder(std::function<QString()> choose);                   // Add Debugging Folder…
    void setChooseTarget(std::function<QString(const QString &suggested)> choose);   // Pack…
    void setConfirm(std::function<bool(const QString &question)> confirm);   // Uninstall, Forget Secrets
    // A question with a check box, for Uninstall of a plugin with kept
    // secrets: nullopt when cancelled, else whether the box was ticked.
    void setConfirmWithCheck(
        std::function<std::optional<bool>(const QString &question, const QString &check)> confirm);
    void setInform(std::function<void(const QString &text)> inform);         // errors and results
    // Runs the install dialog; the default calls exec().
    void setExec(std::function<bool(QDialog &dialog)> exec);
    // Opens an installed plugin's updateUrl, which the user installed, and
    // a folder for Show in Folder. The default asks the system.
    void setUrlOpener(std::function<void(const QUrl &url)> open);

    // The commands, for tests. Each acts on the plugin or folder given, as
    // its button does on the selected row.
    void installPlugin();
    void showAccounts();
    void addDebugFolder();
    void removeDebugFolder(const QString &dir);
    void uninstall(const QString &id);
    void forgetSecrets(const QString &id);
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
