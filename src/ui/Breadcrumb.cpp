#include "ui/Breadcrumb.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>

namespace mirantepages {

namespace {

// A button reads "&" as the start of a mnemonic.
QString buttonText(QString text) { return text.replace(QLatin1Char('&'), QStringLiteral("&&")); }

} // namespace

Breadcrumb::Breadcrumb(QWidget *parent) : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(4, 2, 4, 2);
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
            separator->setEnabled(false);   // dimmed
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
        if (i == segments.size() - 1) {
            QFont font = button->font();
            font.setBold(true);
            button->setFont(font);
        }
        connect(button, &QToolButton::clicked, this, [this, i] { emit segmentClicked(i); });
        m_layout->insertWidget(m_layout->count() - 1, button);
        m_buttons << button;
        m_parts << button;
    }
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
