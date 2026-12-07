// Adapted from mirante-core src/ui/ProjectDialog.cpp.
#include "ui/ProjectDialog.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct ProjectDialog::Private {
};

ProjectDialog::ProjectDialog(const Project &, const Model &, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
ProjectDialog::~ProjectDialog() = default;
Project ProjectDialog::value() const { return {}; }
void ProjectDialog::setName(const QString &) {}
void ProjectDialog::setGroupId(const QString &) {}
void ProjectDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
