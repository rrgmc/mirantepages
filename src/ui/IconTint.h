#pragma once

#include <QColor>
#include <QIcon>
#include <QSize>

#include <optional>

class QPixmap;

namespace mirantepages {

// The one colour of every visible pixel, as of a line icon or a logo drawn in
// the text colour; edges only differ in their opacity. None for an icon in
// several colours, or without a pixel opaque enough to count.
std::optional<QColor> singleColour(const QPixmap &pixmap);

// The icon's shape in one colour.
QIcon tinted(const QIcon &icon, const QSize &size, qreal dpr, const QColor &colour);

} // namespace mirantepages
