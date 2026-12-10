#pragma once

#include <QDialog>
#include <QUrl>

#include <functional>
#include <memory>

namespace mirantepages {

class EntityActions;
class PluginLibrary;

// The plugins of this computer: Install Plugin…, Get New Version,
// Uninstall, Show in Folder and Pack…, the debugging folders, and the
// section "Used by this workspace". See
// docs/research/plugin-system.md#pluginsdialog.
class PluginsDialog : public QDialog {
    Q_OBJECT
public:
    // actions may be null, as in tests: then Remove from Workspace is
    // hidden. openUntrustedUrl opens a workspace entry's updateUrl after
    // asking; null opens nothing.
    PluginsDialog(PluginLibrary &library, EntityActions *actions, std::function<void(const QUrl &)> openUntrustedUrl,
                  QWidget *parent = nullptr);
    ~PluginsDialog() override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
