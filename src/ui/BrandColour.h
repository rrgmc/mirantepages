#pragma once

#include <QColor>

class QPalette;

namespace mirantepages {

// The WCAG 2 contrast ratio of two colours, from 1 (the same) to 21 (black
// on white). Alpha is ignored.
double contrastRatio(const QColor &a, const QColor &b);

// The contrast below which a brand logo is drawn in the text colour instead.
constexpr double minimumLogoContrast = 1.6;

// The colour to draw a logo of colour brand in on palette's window: brand,
// unless it stands out from the window colour by less than
// minimumLogoContrast, as a black logo in dark mode; then the text colour.
QColor logoColour(const QColor &brand, const QPalette &palette);

} // namespace mirantepages
