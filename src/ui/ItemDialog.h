#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>
#include <vector>

namespace mirantepages {

class KindRegistry;

// Creates or edits an item: its title, and for a kind that accepts addresses,
// such as a web page, its address. The address must be one the kind accepts;
// OK is refused otherwise, with a line saying why. A new item whose title is
// left empty takes the kind's defaultTitle(); an existing one refuses an
// empty title. Changing the address changes config through
// configFromUrl(), keeping the config's other keys. Renaming clears
// titleFromPage. An item of a kind this build does not know edits its title only.
// For a kind that usesProfile(), and when profiles are given, the dialog
// has a profile choice whose first entry is inheritedText, such as "Same as
// tab group (Work)". For a kind with hasMobileVersion(), a check box sets
// config.mobile (decision 0039).
class ItemDialog : public QDialog {
    Q_OBJECT
public:
    // isNew says whether the item is being created.
    ItemDialog(const Item &item, const KindRegistry &kinds, bool isNew, const std::vector<Profile> &profiles = {},
               const QString &inheritedText = {}, QWidget *parent = nullptr);
    ~ItemDialog() override;
    Item value() const;
    bool hasAddress() const;                 // whether the address field is shown
    void setTitle(const QString &title);     // for tests
    void setAddress(const QString &address); // for tests
    bool hasProfile() const;                 // whether the profile choice is shown
    void setProfile(const QString &id);      // for tests; empty: none of its own
    bool hasMobileVersion() const;           // whether the mobile version check box is shown
    void setMobileVersion(bool on);          // for tests
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
