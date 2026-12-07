#include "ui/TabGroupDialog.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct TabGroupDialog::Private {
};

TabGroupDialog::TabGroupDialog(const TabGroup &, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
TabGroupDialog::~TabGroupDialog() = default;
TabGroup TabGroupDialog::value() const { return {}; }
void TabGroupDialog::setName(const QString &) {}
void TabGroupDialog::setColour(const QString &) {}
void TabGroupDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
