// Adapted from mirante-core src/layout/CellStyle.cpp, with the copies of mix()
// in src/ui/SidebarTree.cpp, SidebarDelegate.cpp, Sidebar.cpp and
// src/layout/HeaderPill.cpp.
#include "ui/Tints.h"

#include "core/GroupColours.h"

#include <QApplication>
#include <QPalette>
#include <QString>
#include <QWidget>

namespace mirantepages::tints {

QColor mix(const QColor &base, const QColor &colour, qreal amount)
{
    return QColor::fromRgbF(float(base.redF() + (colour.redF() - base.redF()) * amount),
                            float(base.greenF() + (colour.greenF() - base.greenF()) * amount),
                            float(base.blueF() + (colour.blueF() - base.blueF()) * amount));
}

// The window colour comes from the application palette, so calling it again,
// as a widget does when the palette changes, replaces the tint instead of
// adding to it. An invalid colour means the highlight colour.
void tintHeader(QWidget *widget, qreal strength, const QColor &colour)
{
    const QPalette base = QApplication::palette();
    const QColor tint = colour.isValid() ? colour : base.color(QPalette::Highlight);
    QPalette palette = widget->palette();
    palette.setColor(QPalette::Window, mix(base.color(QPalette::Window), tint, strength));
    widget->setPalette(palette);
    widget->setBackgroundRole(QPalette::Window);
    widget->setAutoFillBackground(true);
}

// Dark text on amber, readable in light and dark modes.
QColor problemFill() { return QColor(0xf2, 0xb8, 0x3a); }

QColor problemText() { return QColor(0x3d, 0x2a, 0x00); }

QColor temporaryTabFill(const QPalette &palette)
{
    return mix(palette.color(QPalette::Window), problemFill(), temporaryTabStrength);
}

QColor tabGroupColour(const QString &name, const QPalette &palette)
{
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    return QColor(tabgroupcolours::hex(name, dark));
}

} // namespace mirantepages::tints
