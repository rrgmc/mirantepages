#include "ui/SettingsDialog.h"

#include "core/DeviceSettings.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct SettingsDialog::Private {
};

SettingsDialog::SettingsDialog(DeviceSettings &, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
}

SettingsDialog::~SettingsDialog() = default;

int SettingsDialog::loadAtOnce() const { return 3; }

int SettingsDialog::hiddenPageLimit() const { return 12; }

void SettingsDialog::setLoadAtOnce(int) {}

void SettingsDialog::setHiddenPageLimit(int) {}

void SettingsDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
