// Adapted from mirante-core src/ui/GroupDialog.h.
#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>
#include <vector>

namespace mirantepages {

// Creates or edits a group: its name, colour and profile. OK is refused
// while the name is empty. The profile choice shows only when profiles are
// given; its first entry is inheritedText, such as "Workspace default
// (Default)", and stands for no profile of the group's own.
class GroupDialog : public QDialog {
    Q_OBJECT
public:
    explicit GroupDialog(const Group &group, const std::vector<Profile> &profiles = {},
                         const QString &inheritedText = {}, QWidget *parent = nullptr);
    ~GroupDialog() override;
    // The group with the edited fields; every other field as given. A colour
    // chosen in the dialog is stored; otherwise the group's own is kept, so
    // a group without one stays without one.
    Group value() const;
    // The colour shown as chosen: the group's own, or its palette colour.
    QString colour() const;
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests; as if chosen in the dialog
    void setProfile(const QString &id);      // for tests; empty: none of its own
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
