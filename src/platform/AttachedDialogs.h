// Adapted from mirante-core src/platform/AttachedDialogs.h.
#pragma once

class QDialog;
class QWidget;

namespace mirantepages::platform {

// On macOS, a modal dialog of the main window is attached to that window as
// a child window while it is shown. It then stays directly above its window
// and comes forward with it, so another app's window cannot come between
// them. On Windows and Linux nothing changes. See
// docs/ui.md#look. Implemented in AttachedDialogs_macos.cpp, with the AppKit
// part in AttachedDialogs_macos.mm, and in AttachedDialogs_windows_linux.cpp.

// Watches every dialog the application shows. main.cpp calls it once, after
// the QApplication exists.
void installAttachedDialogs();

// The window a dialog is attached to while shown: on macOS, the visible
// window of a modal dialog's parent, unless that window is itself a dialog
// or the dialog is not shown on screen because it shows a native dialog
// instead. Null otherwise. For tests.
QWidget *attachTarget(const QDialog *dialog);

} // namespace mirantepages::platform
