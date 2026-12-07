#include "ui/ProfileChooser.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
ProfileChooser::ProfileChooser(const std::vector<Profile> &, const QString &inheritedText, QWidget *parent)
    : QComboBox(parent)
{
    addItem(inheritedText);
}

QString ProfileChooser::profile() const { return {}; }

void ProfileChooser::setProfile(const QString &) {}

} // namespace mirantepages
