#include "ui/PluginsDialog.h"

#include "plugins/PluginLibrary.h"

namespace mirantepages {

// Part E fills this in.

struct PluginsDialog::Private {
    PluginLibrary &library;
    EntityActions *actions;
    std::function<void(const QUrl &)> openUntrustedUrl;
};

PluginsDialog::PluginsDialog(PluginLibrary &library, EntityActions *actions,
                             std::function<void(const QUrl &)> openUntrustedUrl, QWidget *parent)
    : QDialog(parent), d(new Private{library, actions, std::move(openUntrustedUrl)})
{
}

PluginsDialog::~PluginsDialog() = default;

} // namespace mirantepages
