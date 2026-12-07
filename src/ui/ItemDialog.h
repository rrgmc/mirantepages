#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

class KindRegistry;

// Creates or edits an item: its title, and for a kind that accepts addresses,
// such as a web page, its address. The address must be one the kind accepts;
// OK is refused otherwise, with a line saying why. A new item whose title is
// left empty takes the kind's defaultTitle(); an existing one refuses an
// empty title. Changing the address changes config through
// configFromUrl(), keeping the config's other keys. Renaming clears
// titleFromPage. An item of a kind this build does not know edits its title only.
class ItemDialog : public QDialog {
    Q_OBJECT
public:
    // isNew says whether the item is being created.
    ItemDialog(const Item &item, const KindRegistry &kinds, bool isNew, QWidget *parent = nullptr);
    ~ItemDialog() override;
    Item value() const;
    bool hasAddress() const;                 // whether the address field is shown
    void setTitle(const QString &title);     // for tests
    void setAddress(const QString &address); // for tests
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
