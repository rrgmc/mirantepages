#pragma once

#include "plugins/PluginLibrary.h"

#include <QDialog>

#include <functional>
#include <memory>

namespace mirantepages {

// Install, update, reinstall or downgrade one plugin, from a checked file:
// its name, id and version, the action, its updateUrl, and the hosts and
// permissions it asks for. A check with an error shows only the error and
// Close. See docs/research/plugin-system.md#plugininstalldialog.
//
// Every text from the file is shown as plain text. Accepting does not
// install: the caller calls PluginLibrary::install() with the check.
class PluginInstallDialog : public QDialog {
    Q_OBJECT
public:
    PluginInstallDialog(const InstallCheck &check, QWidget *parent = nullptr);
    ~PluginInstallDialog() override;

    // The installed snapshot of the plugin, for an update, reinstall or
    // downgrade: the hosts and permissions added or removed since are
    // marked. Null marks none.
    void setInstalled(const PluginSnapshotPtr &installed);

    // The confirm button's text: "Install", "Update from 1.2.0 to 1.3.0",
    // "Reinstall 1.3.0" or "Downgrade from 1.3.0 to 1.2.0"; empty for an
    // error.
    QString actionText() const;
    // The lines of the hosts and permissions lists, as shown, such as
    // "api.example.com (new)"; a permission also has its meaning, as
    // "secrets: values kept in this computer's key store". For tests.
    QStringList hostLines() const;
    QStringList permissionLines() const;
    // For tests: answers the downgrade's second question without showing it.
    void setDowngradeConfirmer(std::function<bool()> confirm);

public slots:
    void accept() override;   // a downgrade asks once more

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
