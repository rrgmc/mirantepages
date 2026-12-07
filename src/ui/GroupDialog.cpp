// Adapted from mirante-core src/ui/GroupDialog.cpp.
#include "ui/GroupDialog.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct GroupDialog::Private {
};

GroupDialog::GroupDialog(const Group &, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
GroupDialog::~GroupDialog() = default;
Group GroupDialog::value() const { return {}; }
QString GroupDialog::colour() const { return {}; }
void GroupDialog::setName(const QString &) {}
void GroupDialog::setColour(const QString &) {}
void GroupDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
