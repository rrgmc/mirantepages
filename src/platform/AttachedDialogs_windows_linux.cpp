// Adapted from mirante-core src/platform/AttachedDialogs.cpp, its part for
// systems other than macOS, where dialogs are not attached to their windows.
#include "platform/AttachedDialogs.h"

namespace mirantepages::platform {

QWidget *attachTarget(const QDialog *) { return nullptr; }

void installAttachedDialogs() {}

} // namespace mirantepages::platform
