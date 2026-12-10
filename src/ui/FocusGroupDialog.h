#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

// Creates or edits a focus tab group: its name and its colour, with the tab
// group's swatches (TabGroupColourChooser). OK is refused while the name is
// empty. See docs/ui.md#focus.
class FocusGroupDialog : public QDialog {
    Q_OBJECT
public:
    explicit FocusGroupDialog(const FocusGroup &focusGroup, QWidget *parent = nullptr);
    ~FocusGroupDialog() override;
    FocusGroup value() const;   // the edited fields; items and every other field as given
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
