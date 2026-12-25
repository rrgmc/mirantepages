#pragma once

#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QSize>
#include <QStringList>

class QWidget;

namespace mirantepages::framecolour {

// The window colour of Settings, which paints the main window's frame: its
// title bar, menu bar, toolbar and sidebar. The tabs, the pages and the
// dialogs keep the system's colours. See docs/ui.md#window-colour and
// decision 0109.

// The colours that Settings offers, as "#rrggbb": soft ones, then muted dark
// ones. They fill a large part of the window, so the group colours, made for
// dots and pills, are too strong here.
const QStringList &presets();

// Black or white, whichever reads better on colour.
QColor textOn(const QColor &colour);

// The fill of a field on the frame: colour, a step towards its text colour.
QColor fieldColour(const QColor &colour);

// The palette of a part of the frame: app, with colour as the window colour
// and text that reads on it. The selection turns into the text colour where
// the highlight colour would not stand out. An invalid colour gives app.
QPalette palette(const QPalette &app, const QColor &colour);

// Marks a widget as part of a frame with a colour, or not. AppStyle and
// SidebarDelegate then keep the icons in it readable.
void setFramed(QWidget *widget, bool framed);
// The mark of the widget, else of the nearest parent that has one.
bool isFramed(const QWidget *widget);

// The icon as it is, or in the text colour if it is of one colour that does
// not stand out from the palette's window colour, as a grey line icon on a
// dark blue. A colour dot always stays as it is.
QIcon readableIcon(const QIcon &icon, const QSize &size, qreal dpr, const QPalette &palette);

} // namespace mirantepages::framecolour
