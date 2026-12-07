#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>
#include <vector>

namespace mirantepages {

// Creates or edits a tab group: its name, its Chrome colour, with a
// TabGroupColourChooser, and its profile. OK is refused while the name is
// empty. The profile choice shows only when profiles are given; its first
// entry is inheritedText, such as "Same as group (Work)".
class TabGroupDialog : public QDialog {
    Q_OBJECT
public:
    explicit TabGroupDialog(const TabGroup &tabGroup, const std::vector<Profile> &profiles = {},
                            const QString &inheritedText = {}, QWidget *parent = nullptr);
    ~TabGroupDialog() override;
    TabGroup value() const;   // the edited fields; items and every other field as given
    void setName(const QString &name);       // for tests
    void setColour(const QString &colour);   // for tests
    void setProfile(const QString &id);      // for tests; empty: none of its own
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
