// Adapted from mirante-core src/layout/CellStyle.h.
#pragma once

#include <QColor>
#include <QtGlobal>

class QPalette;
class QString;
class QWidget;

namespace mirantepages::tints {

constexpr qreal projectStrength = 0.10;    // sidebar project rows
constexpr qreal itemStripStrength = 0.12;  // item tab strip and, in M3, the page toolbar
constexpr qreal breadcrumbStrength = 0.20;  // the breadcrumb's band, above the item tab strip
constexpr qreal openRowStrength = 0.22;
// A pill of a colour, as the sidebar's group headings and the breadcrumb's
// shown place draw it: a light fill and a thin edge in a stronger tint.
constexpr qreal pillFillStrength = 0.28;
constexpr qreal pillEdgeStrength = 0.60;    // the sidebar row of what is shown, as Mirante's hover tint

QColor mix(const QColor &base, const QColor &colour, qreal amount);
// Sets the widget's Window colour to mix(application Window, colour, strength), with autoFillBackground.
void tintHeader(QWidget *widget, qreal strength, const QColor &colour);
QColor problemFill();   // amber
QColor problemText();   // dark text on amber
// The fill of a temporary tab that is not current or selected: amber, mixed into Window.
constexpr qreal temporaryTabStrength = 0.35;
QColor temporaryTabFill(const QPalette &palette);
QColor tabGroupColour(const QString &name, const QPalette &palette);  // dark values when Window is dark

} // namespace mirantepages::tints
