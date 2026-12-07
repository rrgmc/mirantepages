#include "ui/UndoBar.h"

// T0 stubs. Task T4 implements these.

namespace mirantepages {

struct UndoBar::Private {
};

UndoBar::UndoBar(QWidget *parent) : QFrame(parent), d(std::make_unique<Private>()) { hide(); }
UndoBar::~UndoBar() = default;
void UndoBar::showMessage(const QString &) {}
QString UndoBar::text() const { return {}; }
void UndoBar::setTimeout(int) {}

} // namespace mirantepages
