#include "ui/Breadcrumb.h"

#include "ui/ColourDot.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QContextMenuEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPaintEvent>
#include <QToolButton>

namespace mirantepages {

namespace {

// A button reads "&" as the start of a mnemonic.
QString buttonText(QString text) { return text.replace(QLatin1Char('&'), QStringLiteral("&&")); }

// The breadcrumb's text is this much larger than the window's.
constexpr qreal fontScale = 1.15;
// How far the group, project and task are mixed from the window colour
// towards the text colour: muted, so the shown place stands out.
constexpr qreal mutedStrength = 0.62;
// How far the chip reaches past the shown place's button on each side.
constexpr int chipPadding = 4;

// The text colour of a part: the window's text for the shown place, a muted
// mix for the places above it and the separators. A button draws its text
// in ButtonText and its hover fill from WindowText, which stays as it is.
void setTextColour(QWidget *widget, const QPalette &base, bool current)
{
    const QPalette::ColorRole role =
        qobject_cast<QToolButton *>(widget) ? QPalette::ButtonText : QPalette::WindowText;
    QPalette palette = base;
    for (const auto group : {QPalette::Active, QPalette::Inactive}) {
        const QColor text = base.color(group, QPalette::WindowText);
        palette.setColor(group, role,
                         current ? text : tints::mix(base.color(group, QPalette::Window), text, mutedStrength));
    }
    widget->setPalette(palette);
}

} // namespace

Breadcrumb::Breadcrumb(QWidget *parent) : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(6, 4, 6 + chipPadding, 4);
    m_layout->setSpacing(0);
    m_layout->addStretch(1);
}

void Breadcrumb::setSegments(const QList<Segment> &segments)
{
    for (QWidget *part : std::as_const(m_parts))
        delete part;
    m_parts.clear();
    m_buttons.clear();
    m_segments = segments;
    for (int i = 0; i < segments.size(); ++i) {
        const Segment &segment = segments[i];
        if (i > 0) {
            auto *separator = new QLabel(QStringLiteral("›"), this);
            separator->setObjectName(QStringLiteral("breadcrumbSeparator"));
            // The last one leaves room for the chip's padding.
            separator->setContentsMargins(2, 0, i == segments.size() - 1 ? 2 + chipPadding : 2, 0);
            m_layout->insertWidget(m_layout->count() - 1, separator);
            m_parts << separator;
        }
        auto *button = new QToolButton(this);
        button->setObjectName(QStringLiteral("breadcrumbSegment"));
        button->setAutoRaise(true);
        button->setText(buttonText(segment.text));
        if (!segment.icon.isNull()) {
            button->setIcon(segment.icon);
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        }
        connect(button, &QToolButton::clicked, this, [this, i] { emit segmentClicked(i); });
        m_layout->insertWidget(m_layout->count() - 1, button);
        m_buttons << button;
        m_parts << button;
    }
    applyLook();
}

void Breadcrumb::setFocusPath(const QString &id, const QString &name, const QColor &colour)
{
    setSegments({{kFocusId, tr("Focus"), {}}, {id, name, colourDot(colour)}});
}

void Breadcrumb::setBandColour(const QColor &colour)
{
    if (colour == m_band)
        return;
    m_band = colour;
    applyBand();
    applyLook();
}

QColor Breadcrumb::bandColour() const { return m_band; }

void Breadcrumb::setChipColour(const QColor &colour)
{
    if (colour == m_chip)
        return;
    m_chip = colour;
    update();
}

QColor Breadcrumb::chipColour() const { return m_chip; }

// The shown place's button, a pixel in from the bar's top and bottom, and a
// little wider than it.
QRect Breadcrumb::chipRect() const
{
    if (!m_chip.isValid() || m_buttons.isEmpty())
        return {};
    return m_buttons.last()->geometry().adjusted(-chipPadding, 1, chipPadding, -1);
}

// The band is mixed into the application's window colour, so it is set
// again when that palette changes. Without a band, the bar takes its
// parent's palette and draws no background, as before.
void Breadcrumb::applyBand()
{
    if (m_band.isValid()) {
        tints::tintHeader(this, tints::breadcrumbStrength, m_band);
        return;
    }
    setAutoFillBackground(false);
    setPalette(QPalette());
}

// The chip, under the shown place's button, which draws no background of
// its own until the mouse is over it. It is a pill as the sidebar's group
// headings draw it, mixed into the band.
void Breadcrumb::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);
    const QRect rect = chipRect();
    if (rect.isEmpty())
        return;
    const QColor base = palette().color(QPalette::Window);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(tints::mix(base, m_chip, tints::pillEdgeStrength), 1));
    painter.setBrush(tints::mix(base, m_chip, tints::pillFillStrength));
    const QRectF shape = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radius = shape.height() / 2;
    painter.drawRoundedRect(shape, radius, radius);
}

// Larger text than the window's. The places above the shown one are in a
// medium weight and a muted colour; the shown place is bold, in the full
// text colour. The separators are muted, as the places above.
void Breadcrumb::applyLook()
{
    QFont base = font();
    if (base.pointSizeF() > 0)
        base.setPointSizeF(base.pointSizeF() * fontScale);
    else
        base.setPixelSize(qRound(base.pixelSize() * fontScale));
    const int extent = QFontMetrics(base).height();
    for (int i = 0; i < m_buttons.size(); ++i) {
        QToolButton *button = m_buttons[i];
        const bool current = i == m_buttons.size() - 1;
        QFont font = base;
        font.setWeight(current ? QFont::Bold : QFont::Medium);
        button->setFont(font);
        button->setIconSize(QSize(extent, extent));
        setTextColour(button, palette(), current);
    }
    for (QWidget *part : std::as_const(m_parts)) {
        if (qobject_cast<QToolButton *>(part))
            continue;
        part->setFont(base);
        setTextColour(part, palette(), false);
    }
}

void Breadcrumb::changeEvent(QEvent *event)
{
    // A child's own palette or font does not reach here, and the band sets
    // its palette only on a change of the application's, so this does not loop.
    if (event->type() == QEvent::ApplicationPaletteChange)
        applyBand();
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange
        || event->type() == QEvent::FontChange)
        applyLook();
    QWidget::changeEvent(event);
}

QList<Breadcrumb::Segment> Breadcrumb::segments() const { return m_segments; }

QStringList Breadcrumb::texts() const
{
    QStringList texts;
    for (const Segment &segment : m_segments)
        texts << segment.text;
    return texts;
}

QToolButton *Breadcrumb::button(int index) const { return m_buttons.value(index); }

void Breadcrumb::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_segments.isEmpty())
        return;
    emit menuRequested(event->globalPos());
    event->accept();
}

} // namespace mirantepages
