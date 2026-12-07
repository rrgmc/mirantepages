#include "ui/ProfileChooser.h"

#include <algorithm>

namespace mirantepages {

ProfileChooser::ProfileChooser(const std::vector<Profile> &profiles, const QString &inheritedText, QWidget *parent)
    : QComboBox(parent)
{
    // The first entry has no id: no profile of the entity's own.
    addItem(inheritedText, QString());

    std::vector<Profile> sorted = profiles;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Profile &a, const Profile &b) {
        const int byName = a.name.compare(b.name, Qt::CaseInsensitive);
        return byName != 0 ? byName < 0 : a.id < b.id;
    });
    for (const Profile &profile : sorted)
        addItem(profile.name.isEmpty() ? profile.id : profile.name, profile.id);
}

QString ProfileChooser::profile() const { return currentData().toString(); }

void ProfileChooser::setProfile(const QString &id)
{
    if (id.isEmpty()) {
        setCurrentIndex(0);
        return;
    }
    int index = findData(id);
    if (index < 0) {
        // Kept, so the item does not lose its profile by opening the dialog.
        addItem(tr("Unknown profile"), id);
        index = count() - 1;
    }
    setCurrentIndex(index);
}

} // namespace mirantepages
