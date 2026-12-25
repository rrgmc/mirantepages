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

// A filled rounded square in colour, the size of colourDot()'s dot, with the
// same ring in its Selected mode. It marks a task's colour, as the dot marks
// a tab group's.
QIcon colourSquare(const QColor &colour);

// A larger circle in colour, with an edge a step from it towards the text
// colour. For a choice of pale or dark colours, which would hardly show on
// the dialog's background without one.
QIcon outlinedColourDot(const QColor &colour);

// Whether icon was made by one of the functions above. AppStyle keeps the
// colour of such icons on the current tab instead of tinting them.
bool isColourDot(const QIcon &icon);

} // namespace mirantepages
