#include "ui/PluginInstallDialog.h"

namespace mirantepages {

// Part E fills this in.

struct PluginInstallDialog::Private {
    std::function<bool()> confirmDowngrade;
};

PluginInstallDialog::PluginInstallDialog(const InstallCheck &check, QWidget *parent)
    : QDialog(parent), d(new Private)
{
    (void)check;
}

PluginInstallDialog::~PluginInstallDialog() = default;
QString PluginInstallDialog::actionText() const { return {}; }

void PluginInstallDialog::setDowngradeConfirmer(std::function<bool()> confirm)
{
    d->confirmDowngrade = std::move(confirm);
}

void PluginInstallDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
