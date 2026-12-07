#include "ui/ItemDialog.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct ItemDialog::Private {
};

ItemDialog::ItemDialog(const Item &, const KindRegistry &, bool, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
ItemDialog::~ItemDialog() = default;
Item ItemDialog::value() const { return {}; }
bool ItemDialog::hasAddress() const { return false; }
void ItemDialog::setTitle(const QString &) {}
void ItemDialog::setAddress(const QString &) {}
void ItemDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
