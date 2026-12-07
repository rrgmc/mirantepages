// Adapted from mirante-core src/ui/SidebarDelegate.cpp.
#include "ui/SidebarDelegate.h"

#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QPainter>
#include <QStyle>

namespace mirantepages {

namespace {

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

// The width the count takes from the row, gaps included, or 0 without one.
int countSpace(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    return hasCount(index) ? countWidth(option, index) + countMargin + countGap : 0;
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
        painter->setPen(QPen(tints::mix(base, colour, 0.6), 1));
        painter->setBrush(tints::mix(base, colour, 0.28));
        painter->drawRoundedRect(pill.adjusted(0.5, 0.5, -0.5, -0.5), height / 2, height / 2);
    }
    painter->setFont(opt.font);
    painter->setPen(opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
    painter->drawText(pill.adjusted(padding, 0, -padding, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
    painter->restore();
}

} // namespace

SidebarDelegate::SidebarDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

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
    painter->restore();
}

// Rows a little taller than the default, as in macOS sidebars, and group
// headings taller still, for their pill. A row with a count asks for its width.
QSize SidebarDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const bool group = kindOf(index) == SidebarModel::Kind::Group;
    return QStyledItemDelegate::sizeHint(option, index) + QSize(countSpace(option, index), group ? 10 : 4);
}

void SidebarDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
    // A row with a count leaves the count's space at its right, so the text
    // is elided before the count.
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
}

} // namespace mirantepages
