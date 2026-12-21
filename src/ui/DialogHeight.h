#pragma once

class QWidget;

namespace mirantepages {

// Keeps a window's minimum height at what its layout needs at the window's
// width, wrapped text included, now and whenever the layout or the width
// changes; a window shorter than that grows. sizeHint() and the layout's
// minimum size ignore word wrapping, so a dialog with wrapped text sized by
// them can cut off its buttons, as Qt 6.10's larger macOS controls do. Call
// it once the window's layout is built.
void fitHeightToWidth(QWidget *window);

} // namespace mirantepages
