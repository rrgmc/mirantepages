// Adapted from mirante-core src/ui/TaskDialog.cpp.
#include "ui/TaskDialog.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct TaskDialog::Private {
};

TaskDialog::TaskDialog(const Task &, const Model &, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
TaskDialog::~TaskDialog() = default;
Task TaskDialog::value() const { return {}; }
void TaskDialog::setTitle(const QString &) {}
void TaskDialog::setProjectId(const QString &) {}
void TaskDialog::setState(TaskState) {}
void TaskDialog::accept() { QDialog::accept(); }

} // namespace mirantepages
