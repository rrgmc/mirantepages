// Adapted from mirante-core src/ui/ConflictBar.cpp.
#include "ui/ConflictBar.h"

// T0 stubs. Task T4 implements these.

namespace mirantepages {

struct ConflictBar::Private {
};

ConflictBar::ConflictBar(Store &, const Model &, QWidget *parent) : QFrame(parent), d(std::make_unique<Private>())
{
    hide();
}
ConflictBar::~ConflictBar() = default;
QString ConflictBar::describe(const Store::Conflict &conflict, const Model &) { return conflict.file; }
void ConflictBar::setConfirm(std::function<bool(const QString &)>) {}
int ConflictBar::lineCount() const { return 0; }

} // namespace mirantepages
