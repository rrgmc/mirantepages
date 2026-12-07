#include "ui/InstallExtensionDialog.h"

namespace mirantepages {

// Stub for T0; T5 implements it.
struct InstallExtensionDialog::Private {
    QString folder;
    std::function<void(const QString &)> opener;
};

InstallExtensionDialog::InstallExtensionDialog(const QString &folder, bool, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->folder = folder;
}

InstallExtensionDialog::~InstallExtensionDialog() = default;
QString InstallExtensionDialog::folder() const { return d->folder; }
bool InstallExtensionDialog::folderFound() const { return false; }
QString InstallExtensionDialog::stepsText() const { return {}; }
void InstallExtensionDialog::setFolderOpener(std::function<void(const QString &)> opener)
{
    d->opener = std::move(opener);
}
void InstallExtensionDialog::showFolder() {}
void InstallExtensionDialog::copyAddress() {}

} // namespace mirantepages
