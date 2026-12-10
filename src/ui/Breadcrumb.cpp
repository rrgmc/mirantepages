#include "ui/Breadcrumb.h"

#include "ui/ColourDot.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QContextMenuEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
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
    m_layout->setContentsMargins(4, 3, 4, 3);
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
            separator->setContentsMargins(2, 0, 2, 0);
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
    // A child's own palette or font does not reach here, so this does not loop.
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
