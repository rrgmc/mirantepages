// Adapted from mirante-core src/ui/SidebarDelegate.cpp.
#include "ui/SidebarDelegate.h"

#include "ui/ColourDot.h"
#include "ui/FrameColour.h"
#include "ui/PaintedIconEngine.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QPainter>
#include <QStyle>

namespace mirantepages {

namespace {

// Corner radius of the project marker, as a share of its side.
constexpr qreal squareRadius = 0.25;

// Mirante's marker of a Normal project or task: a faint blue, as Mirante Pages
// has no priorities (decision 0020).
QColor markerColour()
{
    QColor colour(0x3b, 0x82, 0xf6);
    colour.setAlphaF(0.35f);
    return colour;
}

// A filled dot or rounded square, half the size of the icon, drawn at any
// size, as Mirante's sidebar markers.
class MarkerIconEngine : public PaintedIconEngine
{
public:
    MarkerIconEngine(const QColor &colour, bool square) : m_colour(colour), m_square(square) {}

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode, QIcon::State) override
    {
        const qreal side = qMin(rect.width(), rect.height()) / 2.0;
        const QRectF dot(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0, side,
                         side);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_colour);
        if (m_square)
            painter->drawRoundedRect(dot, side * squareRadius, side * squareRadius);
        else
            painter->drawEllipse(dot);
        painter->restore();
    }

    QIconEngine *clone() const override { return new MarkerIconEngine(m_colour, m_square); }

private:
    QColor m_colour;
    bool m_square;
};

// The markers' strength on a window colour, in its text colour: the faint
// blue would not show on every colour.
constexpr float framedMarkerAlpha = 0.45f;

// How far the Focus heading's text goes from the background towards the text
// colour: muted, as the places above the shown one in the breadcrumb.
constexpr qreal mutedStrength = 0.62;

// The space between the count and the text, and between the count and the
// right edge of the selection. Mirante's attention badge keeps the same gaps.
constexpr int countGap = 4;

// From the right edge of the row to the count's right edge. The row reaches
// the viewport's edge, and the selection is inset from it, so the count sits
// inside the selection.
constexpr int countMargin = SidebarTree::selectionInset + countGap;

SidebarModel::Kind kindOf(const QModelIndex &index)
{
    return SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());
}

bool hasCount(const QModelIndex &index)
{
    return index.data(SidebarModel::CountRole).isValid();
}

QString countText(const QModelIndex &index)
{
    return QString::number(index.data(SidebarModel::CountRole).toInt());
}

// The count's font: the view's font. It does not follow the row's font.
QFont countFont(const QStyleOptionViewItem &option)
{
    return option.widget ? option.widget->font() : QApplication::font();
}

int countWidth(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    return QFontMetrics(countFont(option)).horizontalAdvance(countText(index));
}

bool hasFocusMarker(const QModelIndex &index)
{
    return index.data(SidebarModel::FocusMarkerRole).isValid();
}

// The focus marker is as wide as the row's icon.
int focusMarkerWidth(const QStyleOptionViewItem &option)
{
    return option.decorationSize.width();
}

// The width the count or the focus marker takes from the row, gaps included,
// or 0 without either. Rows with a count are never in a focus tab group.
int countSpace(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (hasCount(index))
        return countWidth(option, index) + countMargin + countGap;
    if (hasFocusMarker(index))
        return focusMarkerWidth(option) + countMargin + countGap;
    return 0;
}

bool isClosed(const QModelIndex &index)
{
    return index.data(SidebarModel::ClosedRole).toBool();
}

// A group's name in a pill of the group's colour: a light tint of it behind
// the name, and a thin edge in a stronger tint. On the selected row the
// selection shows instead, and the name takes the selection's text colour.
// opt is the row's option after initStyleOption().
void paintGroup(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index)
{
    const QWidget *widget = opt.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
    const QFontMetrics metrics(opt.font);
    const int padding = metrics.height() / 2;
    const QString text = metrics.elidedText(opt.text, Qt::ElideRight, textRect.width() - 2 * padding);
    const qreal height = metrics.height() + 4;
    const QRectF pill(textRect.left(), textRect.center().y() + 0.5 - height / 2,
                      metrics.horizontalAdvance(text) + 2 * padding, height);

    const bool selected = opt.state & QStyle::State_Selected;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QColor colour = index.data(SidebarModel::GroupColourRole).value<QColor>();
    if (!selected && colour.isValid()) {
        const QColor base = opt.palette.color(QPalette::Base);
        painter->setPen(QPen(tints::mix(base, colour, tints::pillEdgeStrength), 1));
        painter->setBrush(tints::mix(base, colour, tints::pillFillStrength));
        painter->drawRoundedRect(pill.adjusted(0.5, 0.5, -0.5, -0.5), height / 2, height / 2);
    }
    painter->setFont(opt.font);
    painter->setPen(opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
    painter->drawText(pill.adjusted(padding, 0, -padding, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
    painter->restore();
}

} // namespace

// Projects get a rounded square and tasks a circle, as in Mirante, so the two
// levels are easy to tell apart. A task with a colour shows a square in its
// colour instead, from SidebarModel.
SidebarDelegate::SidebarDelegate(QObject *parent)
    : QStyledItemDelegate(parent),
      m_projectMarker(new MarkerIconEngine(markerColour(), true)),
      m_taskMarker(taskMarker())
{
}

QIcon SidebarDelegate::taskMarker() { return QIcon(new MarkerIconEngine(markerColour(), false)); }

// The count's place at the right of the row, as high as the row. Empty for a
// row without a count.
QRect SidebarDelegate::countRect(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (!hasCount(index))
        return {};
    const int width = countWidth(option, index);
    const QRect &rect = option.rect;
    return QRect(rect.right() - countMargin - width + 1, rect.top(), width, rect.height());
}

// The focus marker's place at the right of the row, where a count would be,
// as high as the row. Empty for a row outside every focus tab group.
QRect SidebarDelegate::focusMarkerRect(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (!hasFocusMarker(index))
        return {};
    const int width = focusMarkerWidth(option);
    const QRect &rect = option.rect;
    return QRect(rect.right() - countMargin - width + 1, rect.top(), width, rect.height());
}

void SidebarDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Row backgrounds, the selection included, are painted by SidebarTree.
    // The text keeps clear of the count, as initStyleOption() narrows the row.
    // A closed task and every row under it are dimmed, their count too.
    painter->save();
    if (isClosed(index))
        painter->setOpacity(painter->opacity() * dimmedOpacity);
    if (kindOf(index) == SidebarModel::Kind::Group) {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        paintGroup(painter, opt, index);
    } else {
        QStyledItemDelegate::paint(painter, option, index);
    }

    // The count, dimmed, at the right of the row.
    if (hasCount(index)) {
        const QRect count = countRect(option, index);
        const bool selected = option.state & QStyle::State_Selected;
        painter->setOpacity(painter->opacity() * dimmedOpacity);
        painter->setFont(countFont(option));
        painter->setPen(option.palette.color(QPalette::Active, selected ? QPalette::HighlightedText : QPalette::Text));
        painter->drawText(count, Qt::AlignVCenter | Qt::AlignRight, countText(index));
    }
    // The focus marker: the dot of the item's focus tab group, in its colour,
    // as the focus tab group's own row shows it.
    if (hasFocusMarker(index)) {
        const QRect marker = focusMarkerRect(option, index);
        const int side = qMin(marker.width(), option.decorationSize.height());
        const QRect square(marker.left(), marker.top() + (marker.height() - side) / 2, side, side);
        const QColor colour = index.data(SidebarModel::FocusMarkerRole).value<QColor>();
        const bool selected = option.state & QStyle::State_Selected;
        colourDot(colour).paint(painter, square, Qt::AlignCenter, selected ? QIcon::Selected : QIcon::Normal);
    }
    painter->restore();
}

// Rows a little taller than the default, as in macOS sidebars, and group
// headings taller still, for their pill; the Focus heading as tall as they
// are, without one. A row with a count or a focus marker asks for its width.
QSize SidebarDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const bool group = kindOf(index) == SidebarModel::Kind::Group || kindOf(index) == SidebarModel::Kind::Focus;
    return QStyledItemDelegate::sizeHint(option, index) + QSize(countSpace(option, index), group ? 10 : 4);
}

void SidebarDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
    // A row with a count or a focus marker leaves its space at its right, so
    // the text is elided before it.
    if (const int space = countSpace(*option, index); space > 0)
        option->rect.setRight(qMax(option->rect.left(), option->rect.right() - space));
    // On the selected row's highlight fill, text in the highlighted text
    // colour. The Windows 11 style draws selected text in the normal text
    // colour, which is hard to read on the full highlight.
    if (option->state & QStyle::State_Selected) {
        for (const auto group : {QPalette::Active, QPalette::Inactive}) {
            const QColor text = option->palette.color(QPalette::Active, QPalette::HighlightedText);
            option->palette.setColor(group, QPalette::Text, text);
            option->palette.setColor(group, QPalette::WindowText, text);
        }
    }
    const SidebarModel::Kind kind = kindOf(index);
    // The Focus heading is a bold label in a muted colour, without the pill
    // of a group, so it reads as a heading and not as a group.
    if (kind == SidebarModel::Kind::Focus && !(option->state & QStyle::State_Selected)) {
        for (const auto group : {QPalette::Active, QPalette::Inactive}) {
            const QColor muted = tints::mix(option->palette.color(group, QPalette::Base),
                                            option->palette.color(group, QPalette::Text), mutedStrength);
            option->palette.setColor(group, QPalette::Text, muted);
            option->palette.setColor(group, QPalette::WindowText, muted);
        }
    }
    // The marker takes the place of the icon, which projects and tasks do not
    // have. A task with a colour has its square instead.
    const bool taskSquare = kind == SidebarModel::Kind::Task && !option->icon.isNull();
    if (kind == SidebarModel::Kind::Project || (kind == SidebarModel::Kind::Task && !taskSquare)) {
        option->icon = kind == SidebarModel::Kind::Project ? m_projectMarker : m_taskMarker;
        option->features |= QStyleOptionViewItem::HasDecoration;
        if (framecolour::isFramed(option->widget)) {
            QColor colour = option->palette.color(QPalette::Active, QPalette::Text);
            colour.setAlphaF(framedMarkerAlpha);
            option->icon = QIcon(new MarkerIconEngine(colour, kind == SidebarModel::Kind::Project));
        }
    } else if (!(option->state & QStyle::State_Selected) && framecolour::isFramed(option->widget)) {
        option->icon = framecolour::readableIcon(option->icon, option->decorationSize,
                                                 option->widget->devicePixelRatioF(), option->palette);
    }
}

} // namespace mirantepages
