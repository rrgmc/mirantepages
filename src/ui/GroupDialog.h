// Adapted from mirante-core src/ui/GroupDialog.h.
#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

// Creates or edits a group: its name and colour. The profile comes in M3.
// OK is refused while the name is empty.
class GroupDialog : public QDialog {
    Q_OBJECT
public:
    explicit GroupDialog(const Group &group, QWidget *parent = nullptr);
    ~GroupDialog() override;
    // The group with the edited fields; every other field as given. A colour
    // chosen in the dialog is stored; otherwise the group's own is kept, so
    // a group without one stays without one.
    Group value() const;
    // The colour shown as chosen: the group's own, or its palette colour.
    QString colour() const;
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests; as if chosen in the dialog
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
