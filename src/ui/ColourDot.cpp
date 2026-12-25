// Adapted from mirante-core src/ui/ColourChooser.cpp.
#include "ui/ColourDot.h"

#include "ui/PaintedIconEngine.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QColor>
#include <QPainter>
#include <QPalette>

namespace mirantepages {

namespace {

// The name colourDot() icons report, by which isColourDot() knows them.
constexpr const char *colourDotName = "mirantepages-colour-dot";

// Corner radius of a square swatch, as a share of its side, as the sidebar's
// project marker.
constexpr qreal squareRadius = 0.25;

// How far the edge of an outlined swatch goes from its colour towards the
// text colour.
constexpr qreal edgeStrength = 0.45;

// A colour swatch: a filled circle or rounded square, with a ring in the text
// colour around it while chosen.
class SwatchIconEngine : public PaintedIconEngine
{
public:
    SwatchIconEngine(const QColor &colour, bool square) : m_colour(colour), m_square(square) {}

    void drawShape(QPainter *painter, const QRectF &rect) const
    {
        if (m_square) {
            const qreal radius = rect.width() * squareRadius;
            painter->drawRoundedRect(rect, radius, radius);
        } else {
            painter->drawEllipse(rect);
        }
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal side = qMin(rect.width(), rect.height());
        const QRectF outer(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0,
                           side, side);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (state == QIcon::On) {
            painter->setPen(QPen(QApplication::palette().color(QPalette::WindowText), 1.5));
            painter->setBrush(Qt::NoBrush);
            drawShape(painter, outer.adjusted(1, 1, -1, -1));
        }
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_colour);
        const qreal inset = side * 0.22;
        const QRectF dot = outer.adjusted(inset, inset, -inset, -inset);
        drawShape(painter, dot);
        if (mode == QIcon::Selected) {
            painter->setPen(QPen(QApplication::palette().color(QPalette::Active, QPalette::HighlightedText), 1.5));
            painter->setBrush(Qt::NoBrush);
            drawShape(painter, dot.adjusted(-0.75, -0.75, 0.75, 0.75));
        }
        painter->restore();
    }

    QIconEngine *clone() const override { return new SwatchIconEngine(m_colour, m_square); }

    QString iconName() override { return QString::fromLatin1(colourDotName); }

private:
    QColor m_colour;
    bool m_square;
};

// The swatch of outlinedColourDot().
class OutlinedIconEngine : public PaintedIconEngine
{
public:
    explicit OutlinedIconEngine(const QColor &colour) : m_colour(colour) {}

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode, QIcon::State) override
    {
        const qreal side = qMin(rect.width(), rect.height()) - 3.0;
        QRectF dot(0, 0, side, side);
        dot.moveCenter(QRectF(rect).center());
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(tints::mix(m_colour, QApplication::palette().color(QPalette::WindowText), edgeStrength), 1.25));
        painter->setBrush(m_colour);
        painter->drawEllipse(dot);
        painter->restore();
    }

    QIconEngine *clone() const override { return new OutlinedIconEngine(m_colour); }

    QString iconName() override { return QString::fromLatin1(colourDotName); }

private:
    QColor m_colour;
};

} // namespace

QIcon outlinedColourDot(const QColor &colour) { return QIcon(new OutlinedIconEngine(colour)); }

QIcon colourDot(const QColor &colour) { return QIcon(new SwatchIconEngine(colour, false)); }

QIcon colourSquare(const QColor &colour) { return QIcon(new SwatchIconEngine(colour, true)); }

bool isColourDot(const QIcon &icon) { return icon.name() == QLatin1String(colourDotName); }

} // namespace mirantepages
