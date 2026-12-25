#include "ui/FrameColour.h"

#include "ui/BrandColour.h"
#include "ui/ColourDot.h"
#include "ui/IconTint.h"
#include "ui/Tints.h"

#include <QVariant>
#include <QWidget>

namespace mirantepages::framecolour {

namespace {

constexpr char framedProperty[] = "mirantepagesFramed";

// The least contrast of the selection, and of an icon, with the frame.
constexpr double minimumHighlightContrast = 1.5;
constexpr double minimumIconContrast = 3.0;

// How far placeholder and disabled text go from the frame's colour towards
// its text colour.
constexpr qreal placeholderStrength = 0.65;
constexpr qreal disabledStrength = 0.45;

// How far a field goes from the frame's colour towards its text colour.
constexpr qreal fieldStrength = 0.14;

} // namespace

const QStringList &presets()
{
    static const QStringList colours = {
        QStringLiteral("#fae59a"),   // yellow
        QStringLiteral("#fbdfc4"),   // peach
        QStringLiteral("#f8d8da"),   // rose
        QStringLiteral("#e4dbf5"),   // lavender
        QStringLiteral("#d0e2f7"),   // blue
        QStringLiteral("#cbe8e3"),   // teal
        QStringLiteral("#d8eaca"),   // green
        QStringLiteral("#e5e2d8"),   // sand
        QStringLiteral("#2c3b57"),   // navy
        QStringLiteral("#2e4a41"),   // forest
        QStringLiteral("#4a3551"),   // plum
    };
    return colours;
}

QColor textOn(const QColor &colour)
{
    return contrastRatio(colour, Qt::white) > contrastRatio(colour, Qt::black) ? QColor(Qt::white) : QColor(Qt::black);
}

QColor fieldColour(const QColor &colour) { return tints::mix(colour, textOn(colour), fieldStrength); }

QPalette palette(const QPalette &app, const QColor &colour)
{
    if (!colour.isValid())
        return app;
    const QColor text = textOn(colour);
    QPalette result = app;
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        const QColor shown = group == QPalette::Disabled ? tints::mix(colour, text, disabledStrength) : text;
        result.setColor(group, QPalette::Window, colour);
        for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            result.setColor(group, role, shown);
        result.setColor(group, QPalette::PlaceholderText, tints::mix(colour, text, placeholderStrength));
        if (contrastRatio(app.color(QPalette::Active, QPalette::Highlight), colour) < minimumHighlightContrast) {
            result.setColor(group, QPalette::Highlight, text);
            result.setColor(group, QPalette::HighlightedText, colour);
        }
    }
    return result;
}

void setFramed(QWidget *widget, bool framed) { widget->setProperty(framedProperty, framed); }

bool isFramed(const QWidget *widget)
{
    for (; widget; widget = widget->isWindow() ? nullptr : widget->parentWidget()) {
        if (const QVariant framed = widget->property(framedProperty); framed.isValid())
            return framed.toBool();
    }
    return false;
}

QIcon readableIcon(const QIcon &icon, const QSize &size, qreal dpr, const QPalette &palette)
{
    if (icon.isNull() || isColourDot(icon))
        return icon;
    const std::optional<QColor> colour = singleColour(icon.pixmap(size, dpr));
    if (!colour || contrastRatio(*colour, palette.color(QPalette::Window)) >= minimumIconContrast)
        return icon;
    return tinted(icon, size, dpr, palette.color(QPalette::Active, QPalette::WindowText));
}

} // namespace mirantepages::framecolour
