// Adapted from mirante-core src/ui/ProfilesDialog.cpp.
#include "ui/ProfilesDialog.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct ProfilesDialog::Private {
    WorkspaceInfo workspace;
};

ProfilesDialog::ProfilesDialog(const WorkspaceInfo &workspace, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->workspace = workspace;
}

ProfilesDialog::~ProfilesDialog() = default;

WorkspaceInfo ProfilesDialog::value() const { return d->workspace; }

QStringList ProfilesDialog::removedProfiles() const { return {}; }

void ProfilesDialog::setClearData(std::function<void(const QString &)>) {}

void ProfilesDialog::setConfirm(std::function<bool(const QString &)>) {}

void ProfilesDialog::setAskName(std::function<QString(const QString &, const QString &)>) {}

QString ProfilesDialog::addProfile() { return {}; }

void ProfilesDialog::renameProfile(const QString &) {}

void ProfilesDialog::deleteProfile(const QString &) {}

void ProfilesDialog::setDefault(const QString &) {}

void ProfilesDialog::clearData(const QString &) {}

} // namespace mirantepages
