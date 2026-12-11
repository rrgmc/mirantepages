// Adapted from mirante-core tests/ui/tst_sidebar_delegate.cpp.
//
// Tests SidebarDelegate on rows of a QStandardItemModel: closed rows at half
// opacity, the count at the right with the text kept clear of it, the group
// pill's fill, taller group rows, the selected row's text colour, the muted
// tab group names, the markers of projects and tasks, the Focus heading and
// the focus rows.
#include "ui/SidebarDelegate.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QImage>
#include <QPainter>
#include <QStandardItemModel>
#include <QStyleOptionViewItem>
#include <QTest>

#include <cmath>

using namespace mirantepages;

namespace {

// Exposes initStyleOption, which narrows the row and sets its colours.
class Delegate : public SidebarDelegate {
public:
    using SidebarDelegate::initStyleOption;
};

const QRect rowRect(0, 0, 200, 24);

QStyleOptionViewItem rowOption()
{
    QStyleOptionViewItem option;
    option.rect = rowRect;
    option.decorationSize = QSize(16, 16);
    option.state = QStyle::State_Enabled;
    option.palette.setColor(QPalette::Base, Qt::white);
    option.palette.setColor(QPalette::Text, Qt::black);
    return option;
}

QImage paintRow(const SidebarDelegate &delegate, const QModelIndex &index,
                const QStyleOptionViewItem &option = rowOption())
{
    QImage image(rowRect.size(), QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    delegate.paint(&painter, option, index);
    painter.end();
    return image;
}

// The darkest grey value in the image.
int darkest(const QImage &image)
{
    int value = 255;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x)
            value = qMin(value, qGray(image.pixel(x, y)));
    }
    return value;
}

// The pixels of the columns [from, to) that are not white.
int markedPixels(const QImage &image, int from, int to)
{
    int pixels = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = qMax(0, from); x < qMin(image.width(), to); ++x)
            pixels += image.pixel(x, y) != qRgb(255, 255, 255) ? 1 : 0;
    }
    return pixels;
}

bool near(const QColor &a, const QColor &b, int tolerance = 2)
{
    return std::abs(a.red() - b.red()) <= tolerance && std::abs(a.green() - b.green()) <= tolerance
        && std::abs(a.blue() - b.blue()) <= tolerance;
}

QStandardItem *row(SidebarModel::Kind kind, const QString &text)
{
    auto *item = new QStandardItem(text);
    item->setData(int(kind), SidebarModel::KindRole);
    return item;
}

} // namespace

class TestSidebarDelegate : public QObject {
    Q_OBJECT

private slots:
    // A black decoration on white is black on an open row, and grey on a
    // closed one.
    void closedRowsAtHalfOpacity()
    {
        QStandardItemModel model;
        for (const bool closed : {false, true}) {
            QStandardItem *item = row(SidebarModel::Kind::Item, QString());
            item->setData(QColor(Qt::black), Qt::DecorationRole);
            item->setData(closed, SidebarModel::ClosedRole);
            model.appendRow(item);
        }
        Delegate delegate;
        QCOMPARE(darkest(paintRow(delegate, model.index(0, 0))), 0);
        const int dimmed = darkest(paintRow(delegate, model.index(1, 0)));
        QVERIFY2(std::abs(dimmed - int(255 * (1 - SidebarDelegate::dimmedOpacity))) <= 2,
                 qPrintable(QString::number(dimmed)));
    }

    // The count sits at the right of the row. The text is narrowed so that it
    // elides before the count, and the row asks for the count's width.
    void countAtTheRight()
    {
        QStandardItemModel model;
        const QString longName(60, QLatin1Char('W'));
        QStandardItem *plain = row(SidebarModel::Kind::TabGroup, longName);
        QStandardItem *counted = row(SidebarModel::Kind::TabGroup, longName);
        counted->setData(12, SidebarModel::CountRole);
        model.appendRow(plain);
        model.appendRow(counted);
        const QModelIndex withCount = model.index(1, 0);

        Delegate delegate;
        QStyleOptionViewItem option = rowOption();
        QVERIFY(!SidebarDelegate::countRect(option, model.index(0, 0)).isValid());
        const QRect count = SidebarDelegate::countRect(option, withCount);
        QVERIFY(count.isValid());
        // Inside the selection, which SidebarTree insets from the row's edge.
        QVERIFY(count.right() < rowRect.right() - SidebarTree::selectionInset);
        QVERIFY(count.right() >= rowRect.right() - SidebarTree::selectionInset - 8);
        QCOMPARE(count.top(), rowRect.top());
        QCOMPARE(count.height(), rowRect.height());

        QStyleOptionViewItem narrowed = rowOption();
        delegate.initStyleOption(&narrowed, withCount);
        QVERIFY(narrowed.rect.right() < count.left());
        QStyleOptionViewItem full = rowOption();
        delegate.initStyleOption(&full, model.index(0, 0));
        QCOMPARE(full.rect, rowRect);

        // The count is painted inside its rect, and the elided text stops
        // before the gap in front of it.
        const QImage image = paintRow(delegate, withCount);
        QVERIFY(markedPixels(image, count.left(), count.right() + 1) > 0);
        QCOMPARE(markedPixels(image, narrowed.rect.right() + 1, count.left()), 0);

        QVERIFY(delegate.sizeHint(option, withCount).width() > delegate.sizeHint(option, model.index(0, 0)).width());
    }

    // The pill behind a group's name is mix(Base, colour, 0.28), with an edge
    // of mix(Base, colour, 0.6). A selected group has no pill.
    void groupPill()
    {
        QStandardItemModel model;
        QStandardItem *group = row(SidebarModel::Kind::Group, QStringLiteral("Work"));
        const QColor colour(0xd9, 0x3b, 0x3b);
        group->setData(colour, SidebarModel::GroupColourRole);
        model.appendRow(group);

        Delegate delegate;
        const QColor fill = tints::mix(Qt::white, colour, 0.28);
        const auto fillPixels = [&](const QImage &image) {
            int pixels = 0;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x)
                    pixels += near(image.pixelColor(x, y), fill) ? 1 : 0;
            }
            return pixels;
        };
        QVERIFY(fillPixels(paintRow(delegate, model.index(0, 0))) > 50);

        QStyleOptionViewItem selected = rowOption();
        selected.state |= QStyle::State_Selected;
        QCOMPARE(fillPixels(paintRow(delegate, model.index(0, 0), selected)), 0);
    }

    void groupRowsAreTaller()
    {
        QStandardItemModel model;
        model.appendRow(row(SidebarModel::Kind::Group, QStringLiteral("Work")));
        model.appendRow(row(SidebarModel::Kind::Item, QStringLiteral("Work")));
        Delegate delegate;
        const QStyleOptionViewItem option = rowOption();
        QVERIFY(delegate.sizeHint(option, model.index(0, 0)).height()
                > delegate.sizeHint(option, model.index(1, 0)).height());
    }

    // On the selected row the text takes the highlighted text colour, in the
    // active and inactive groups.
    void selectedTextColour()
    {
        QStandardItemModel model;
        model.appendRow(row(SidebarModel::Kind::Task, QStringLiteral("Task")));
        Delegate delegate;
        QStyleOptionViewItem option = rowOption();
        option.palette.setColor(QPalette::Active, QPalette::HighlightedText, QColor(0x12, 0x34, 0x56));
        option.state |= QStyle::State_Selected;
        delegate.initStyleOption(&option, model.index(0, 0));
        for (const auto group : {QPalette::Active, QPalette::Inactive}) {
            QCOMPARE(option.palette.color(group, QPalette::Text), QColor(0x12, 0x34, 0x56));
            QCOMPARE(option.palette.color(group, QPalette::WindowText), QColor(0x12, 0x34, 0x56));
        }
    }

    // A tab group's name is in the full text colour, as a task's is, so it
    // does not look disabled.
    void tabGroupTextFull()
    {
        QStandardItemModel model;
        model.appendRow(row(SidebarModel::Kind::TabGroup, QStringLiteral("Tab group")));
        Delegate delegate;
        QStyleOptionViewItem option = rowOption();
        delegate.initStyleOption(&option, model.index(0, 0));
        for (const auto group : {QPalette::Active, QPalette::Inactive}) {
            QCOMPARE(option.palette.color(group, QPalette::Text), QColor(Qt::black));
            QCOMPARE(option.palette.color(group, QPalette::WindowText), QColor(Qt::black));
        }
    }

    // Projects and tasks show Mirante's marker in place of an icon: a faint
    // blue rounded square or circle, half the icon's size. Other rows keep
    // their own icon.
    void markers()
    {
        QStandardItemModel model;
        model.appendRow(row(SidebarModel::Kind::Project, QStringLiteral("Project")));
        model.appendRow(row(SidebarModel::Kind::Task, QStringLiteral("Task")));
        model.appendRow(row(SidebarModel::Kind::TabGroup, QStringLiteral("Tab group")));
        Delegate delegate;
        QImage markers[2];
        for (int r = 0; r < 2; ++r) {
            QStyleOptionViewItem option = rowOption();
            delegate.initStyleOption(&option, model.index(r, 0));
            QVERIFY(option.features & QStyleOptionViewItem::HasDecoration);
            QVERIFY(!option.icon.isNull());
            markers[r] = option.icon.pixmap(QSize(16, 16)).toImage();
            // Half the icon: the middle is filled, the corners are clear.
            QVERIFY(qAlpha(markers[r].pixel(8, 8)) > 0);
            QCOMPARE(qAlpha(markers[r].pixel(1, 1)), 0);
        }
        // The square fills the corner of its half-size shape; the circle does not.
        QVERIFY(qAlpha(markers[0].pixel(5, 5)) > qAlpha(markers[1].pixel(4, 4)));
        QStyleOptionViewItem option = rowOption();
        delegate.initStyleOption(&option, model.index(2, 0));
        QVERIFY(option.icon.isNull());
    }

    // The Focus heading is a muted label without a pill, as tall as a group
    // heading; selected, it takes the highlighted text colour.
    void focusHeading()
    {
        QStandardItemModel model;
        model.appendRow(row(SidebarModel::Kind::Focus, QStringLiteral("Focus")));
        model.appendRow(row(SidebarModel::Kind::Group, QStringLiteral("Focus")));
        model.appendRow(row(SidebarModel::Kind::Item, QStringLiteral("Focus")));
        const QModelIndex heading = model.index(0, 0);
        Delegate delegate;

        QStyleOptionViewItem option = rowOption();
        delegate.initStyleOption(&option, heading);
        const QColor muted = tints::mix(Qt::white, Qt::black, 0.62);
        for (const auto group : {QPalette::Active, QPalette::Inactive}) {
            QCOMPARE(option.palette.color(group, QPalette::Text), muted);
            QCOMPARE(option.palette.color(group, QPalette::WindowText), muted);
        }
        QVERIFY(option.icon.isNull());
        // Its darkest pixel is the muted text, not black: no pill edge or
        // full-colour text.
        const int darkestPixel = darkest(paintRow(delegate, heading));
        QVERIFY2(darkestPixel >= qGray(muted.rgb()) - 4, qPrintable(QString::number(darkestPixel)));
        QVERIFY(darkestPixel < 255);

        QStyleOptionViewItem selected = rowOption();
        selected.palette.setColor(QPalette::Active, QPalette::HighlightedText, QColor(0x12, 0x34, 0x56));
        selected.state |= QStyle::State_Selected;
        delegate.initStyleOption(&selected, heading);
        QCOMPARE(selected.palette.color(QPalette::Active, QPalette::Text), QColor(0x12, 0x34, 0x56));

        const QStyleOptionViewItem plain = rowOption();
        QCOMPARE(delegate.sizeHint(plain, heading).height(), delegate.sizeHint(plain, model.index(1, 0)).height());
        QVERIFY(delegate.sizeHint(plain, heading).height() > delegate.sizeHint(plain, model.index(2, 0)).height());
    }

    // Focus tab groups are drawn as tab groups, with their count at the
    // right, and their rows as item rows: full text colour, their own icon.
    void focusRowsAsTabGroupsAndItems()
    {
        QStandardItemModel model;
        QStandardItem *group = row(SidebarModel::Kind::FocusGroup, QStringLiteral("Today"));
        group->setData(3, SidebarModel::CountRole);
        model.appendRow(group);
        model.appendRow(row(SidebarModel::Kind::FocusItem, QStringLiteral("Page")));
        Delegate delegate;
        for (int r = 0; r < 2; ++r) {
            QStyleOptionViewItem option = rowOption();
            delegate.initStyleOption(&option, model.index(r, 0));
            QCOMPARE(option.palette.color(QPalette::Active, QPalette::Text), QColor(Qt::black));
            QVERIFY(option.icon.isNull());
        }
        const QStyleOptionViewItem option = rowOption();
        const QRect count = SidebarDelegate::countRect(option, model.index(0, 0));
        QVERIFY(count.isValid());
        QVERIFY(markedPixels(paintRow(delegate, model.index(0, 0)), count.left(), count.right() + 1) > 0);
    }

    // An item in a focus tab group shows a dot in that group's colour at the
    // right of its row, where a count would be; the text is kept clear of it.
    void focusMarkerAtTheRight()
    {
        QStandardItemModel model;
        const QString longName(60, QLatin1Char('W'));
        model.appendRow(row(SidebarModel::Kind::Item, longName));
        QStandardItem *focused = row(SidebarModel::Kind::Item, longName);
        const QColor colour(0x80, 0x00, 0xff);
        focused->setData(colour, SidebarModel::FocusMarkerRole);
        model.appendRow(focused);
        const QModelIndex withMarker = model.index(1, 0);

        Delegate delegate;
        const QStyleOptionViewItem option = rowOption();
        QVERIFY(!SidebarDelegate::focusMarkerRect(option, model.index(0, 0)).isValid());
        const QRect marker = SidebarDelegate::focusMarkerRect(option, withMarker);
        QVERIFY(marker.isValid());
        QVERIFY(marker.right() < rowRect.right() - SidebarTree::selectionInset);
        QCOMPARE(marker.width(), option.decorationSize.width());

        QStyleOptionViewItem narrowed = rowOption();
        delegate.initStyleOption(&narrowed, withMarker);
        QVERIFY(narrowed.rect.right() < marker.left());

        const QImage image = paintRow(delegate, withMarker);
        QVERIFY(near(image.pixelColor(marker.center()), colour));
        QCOMPARE(markedPixels(image, narrowed.rect.right() + 1, marker.left()), 0);

        QVERIFY(delegate.sizeHint(option, withMarker).width() > delegate.sizeHint(option, model.index(0, 0)).width());
    }
};

QTEST_MAIN(TestSidebarDelegate)
#include "tst_sidebar_delegate.moc"
