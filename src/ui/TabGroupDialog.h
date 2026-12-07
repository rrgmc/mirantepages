#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

// Creates or edits a tab group: its name and its Chrome colour, with a
// TabGroupColourChooser. The profile comes in M3. OK is refused while the
// name is empty.
class TabGroupDialog : public QDialog {
    Q_OBJECT
public:
    explicit TabGroupDialog(const TabGroup &tabGroup, QWidget *parent = nullptr);
    ~TabGroupDialog() override;
    TabGroup value() const;   // the edited fields; items and every other field as given
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
