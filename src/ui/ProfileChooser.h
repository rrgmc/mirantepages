#pragma once

#include "core/Entities.h"

#include <QComboBox>
#include <QString>

#include <vector>

namespace mirantepages {

// The profile choice of the group, tab group and item dialogs: a first entry
// that stands for no profile of its own, such as "Same as group (Work)",
// then the workspace's profiles by name. A profile id the workspace does not
// list shows as "Unknown profile" and is kept until another is chosen. See
// docs/ui.md#profiles.
class ProfileChooser : public QComboBox {
    Q_OBJECT
public:
    ProfileChooser(const std::vector<Profile> &profiles, const QString &inheritedText, QWidget *parent = nullptr);
    QString profile() const;              // empty for the first entry
    void setProfile(const QString &id);   // empty: the first entry
};

} // namespace mirantepages
