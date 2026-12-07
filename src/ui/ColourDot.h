// Adapted from mirante-core src/ui/ColourChooser.h.
#pragma once

#include <QIcon>

class QColor;

namespace mirantepages {

// A filled circle in colour, for a swatch or a tab. In its Selected mode, as
// on the current tab, a ring in the highlighted text colour hugs the dot, so
// it stays visible on the highlight fill. AppStyle keeps its colour on the
// current tab.
QIcon colourDot(const QColor &colour);

// Whether icon was made by colourDot(). AppStyle keeps the colour of such
// icons on the current tab instead of tinting them.
bool isColourDot(const QIcon &icon);

} // namespace mirantepages
