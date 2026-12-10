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
class PluginInstallDialog : public QDialog {
    Q_OBJECT
public:
    PluginInstallDialog(const InstallCheck &check, QWidget *parent = nullptr);
    ~PluginInstallDialog() override;

    // The confirm button's text: "Install", "Update from 1.2.0 to 1.3.0",
    // "Reinstall 1.3.0" or "Downgrade from 1.3.0 to 1.2.0"; empty for an
    // error.
    QString actionText() const;
    // For tests: answers the downgrade's second question without showing it.
    void setDowngradeConfirmer(std::function<bool()> confirm);

public slots:
    void accept() override;   // a downgrade asks once more

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
