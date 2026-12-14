#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

class Model;

// Creates or edits a focus tab group: its name, its colour, with the tab
// group's swatches (TabGroupColourChooser), and the group it belongs to for
// the group filter. The group list holds "No group" first, then every group
// in sidebar order. OK is refused while the name is empty. See
// docs/ui.md#focus and docs/ui.md#group-filter.
class FocusGroupDialog : public QDialog {
    Q_OBJECT
public:
    FocusGroupDialog(const FocusGroup &focusGroup, const Model &model, QWidget *parent = nullptr);
    ~FocusGroupDialog() override;
    FocusGroup value() const;   // the edited fields; items and every other field as given
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests
    void setGroup(const QString &groupId);   // for tests; empty for no group
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
