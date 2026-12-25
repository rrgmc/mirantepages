// Tests AppStyle and the look helpers: tab metrics and close buttons, the
// current tab's fill and icon colours, push buttons without a focus ring, the
// sidebar tree's class name, colour dots, line icons, tab bar selection, and
// the tints in light and dark palettes. States are set on style options
// directly, so no test depends on the mouse.
#include "core/GroupColours.h"
#include "ui/AppStyle.h"
#include "ui/ColourDot.h"
#include "ui/FrameColour.h"
#include "ui/IconTint.h"
#include "ui/LineIcons.h"
#include "ui/SidebarTree.h"
#include "ui/TabBars.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QStyleOptionTab>
#include <QTabBar>
#include <QTest>
#include <QTreeView>
#include <QWidget>

#include <cmath>

using namespace mirantepages;

namespace {

QImage blankImage(const QSize &size)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

bool near(const QColor &a, const QColor &b, int tolerance = 2)
{
    return std::abs(a.red() - b.red()) <= tolerance && std::abs(a.green() - b.green()) <= tolerance
        && std::abs(a.blue() - b.blue()) <= tolerance;
}

// The opaque pixels of an image, which antialiasing leaves exact.
QList<QColor> opaquePixels(const QImage &image)
{
    QList<QColor> pixels;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor colour = image.pixelColor(x, y);
            if (colour.alpha() == 255)
                pixels.append(colour);
        }
    }
    return pixels;
}

bool isTransparent(const QImage &image)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).alpha() != 0)
                return false;
        }
    }
    return true;
}

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
    palette.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Base, QColor(0x28, 0x28, 0x28));
    palette.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Button, QColor(0x32, 0x32, 0x32));
    palette.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xd0));
    palette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    return palette;
}

// A selected tab's option, with a highlight and highlighted text that no
// platform uses, so the test can tell them apart.
QStyleOptionTab selectedTab(const QRect &rect)
{
    QStyleOptionTab option;
    option.rect = rect;
    option.state = QStyle::State_Enabled | QStyle::State_Selected;
    option.shape = QTabBar::RoundedNorth;
    option.position = QStyleOptionTab::OnlyOneTab;
    option.iconSize = QSize(16, 16);
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        option.palette.setColor(group, QPalette::Highlight, QColor(0x10, 0xa0, 0x30));
        option.palette.setColor(group, QPalette::HighlightedText, QColor(0xff, 0x00, 0x00));
    }
    return option;
}

} // namespace

class TestAppStyle : public QObject
{
    Q_OBJECT

private:
    QPalette m_palette;

private slots:
    // Text on the window colour reads, and a selection that would not stand
    // out from it takes the text colour.
    void framePaletteReads()
    {
        QPalette app;
        app.setColor(QPalette::Highlight, QColor(QStringLiteral("#0a60ff")));
        app.setColor(QPalette::HighlightedText, Qt::white);
        QCOMPARE(framecolour::palette(app, QColor()), app);

        const QColor yellow(QStringLiteral("#ffd54a"));
        const QPalette onYellow = framecolour::palette(app, yellow);
        QCOMPARE(onYellow.color(QPalette::Window), yellow);
        QCOMPARE(onYellow.color(QPalette::WindowText), QColor(Qt::black));
        QCOMPARE(onYellow.color(QPalette::Highlight), app.color(QPalette::Highlight));

        const QColor blue(QStringLiteral("#0b5cf0"));
        const QPalette onBlue = framecolour::palette(app, blue);
        QCOMPARE(onBlue.color(QPalette::ButtonText), QColor(Qt::white));
        QCOMPARE(onBlue.color(QPalette::Highlight), QColor(Qt::white));
        QCOMPARE(onBlue.color(QPalette::HighlightedText), blue);
    }

    // A grey line icon keeps its colour on yellow and turns white on navy; a
    // colour dot never changes.
    void frameIconsRead()
    {
        const QSize size(16, 16);
        const QIcon line = lineIcon(QStringLiteral("inbox"));
        const QPalette yellow = framecolour::palette(QPalette(), QColor(QStringLiteral("#ffd54a")));
        const QPalette navy = framecolour::palette(QPalette(), QColor(QStringLiteral("#14213d")));
        QCOMPARE(framecolour::readableIcon(line, size, 1, yellow).cacheKey(), line.cacheKey());
        const auto colour = singleColour(framecolour::readableIcon(line, size, 1, navy).pixmap(size, 1));
        QVERIFY(colour);
        QVERIFY(near(*colour, Qt::white));
        const QIcon dot = colourDot(QColor(QStringLiteral("#14213d")));
        QCOMPARE(framecolour::readableIcon(dot, size, 1, navy).cacheKey(), dot.cacheKey());
    }

    void initTestCase()
    {
        QApplication::setStyle(new AppStyle);
        m_palette = QApplication::palette();
    }

    void cleanup() { QApplication::setPalette(m_palette); }

    void tabsStartAtTheLeft()
    {
        QCOMPARE(QApplication::style()->styleHint(QStyle::SH_TabBar_Alignment), int(Qt::AlignLeft));

        QTabBar bar;
        bar.setExpanding(false);
        bar.addTab(QStringLiteral("First"));
        bar.addTab(QStringLiteral("Second"));
        bar.resize(600, 40);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        QCOMPARE(bar.tabRect(0).left(), 0);
    }

    void closeButtonOnTheRightWithoutOverlap()
    {
        QStyle *style = QApplication::style();
        QCOMPARE(style->styleHint(QStyle::SH_TabBar_CloseButtonPosition), int(QTabBar::RightSide));
        QCOMPARE(style->pixelMetric(QStyle::PM_TabBarTabOverlap), 0);

        QTabBar bar;
        bar.setTabsClosable(true);
        bar.setExpanding(false);
        bar.addTab(QStringLiteral("First"));
        bar.addTab(QStringLiteral("Second tab"));
        bar.addTab(QStringLiteral("Third"));
        bar.resize(600, 40);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));

        for (int i = 0; i < bar.count(); ++i) {
            QCOMPARE(bar.tabButton(i, QTabBar::LeftSide), nullptr);
            QWidget *button = bar.tabButton(i, QTabBar::RightSide);
            QVERIFY(button);
            const QRect tab = bar.tabRect(i);
            QVERIFY(tab.contains(button->geometry()));
            QVERIFY(button->geometry().center().x() > tab.center().x());
            if (i > 0)
                QVERIFY(!bar.tabRect(i - 1).intersects(tab));
        }
    }

    void selectedTabIsFilledWithTheHighlight()
    {
        const QRect rect(0, 0, 80, 30);
        QImage image = blankImage(rect.size());
        const QStyleOptionTab option = selectedTab(rect);
        {
            QPainter painter(&image);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabShape, &option, &painter);
        }
        QCOMPARE(image.pixelColor(rect.center()), QColor(0x10, 0xa0, 0x30));

        // A tab that is neither current nor under the mouse has no fill.
        QStyleOptionTab plain = option;
        plain.state = QStyle::State_Enabled;
        QImage empty = blankImage(rect.size());
        {
            QPainter painter(&empty);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabShape, &plain, &painter);
        }
        QVERIFY(isTransparent(empty));
    }

    void lineIconOnCurrentTabTakesHighlightedText()
    {
        const QRect rect(0, 0, 80, 30);
        QStyleOptionTab option = selectedTab(rect);
        option.icon = lineIcon(QStringLiteral("filter"));
        QVERIFY(!option.icon.isNull());
        QImage image = blankImage(rect.size());
        {
            QPainter painter(&image);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabLabel, &option, &painter);
        }
        const QList<QColor> pixels = opaquePixels(image);
        QVERIFY(!pixels.isEmpty());
        for (const QColor &pixel : pixels)
            QVERIFY2(near(pixel, QColor(0xff, 0x00, 0x00)), qPrintable(pixel.name()));
    }

    void colourDotOnCurrentTabKeepsItsColour()
    {
        const QRect rect(0, 0, 80, 30);
        QStyleOptionTab option = selectedTab(rect);
        const QColor blue(0x20, 0x40, 0xe0);
        option.icon = colourDot(blue);
        QImage image = blankImage(rect.size());
        {
            QPainter painter(&image);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabLabel, &option, &painter);
        }
        bool found = false;
        for (const QColor &pixel : opaquePixels(image))
            found = found || near(pixel, blue);
        QVERIFY(found);
    }

    void pageIconInColourOnCurrentTabKeepsItsColours()
    {
        const QRect rect(0, 0, 80, 30);
        QStyleOptionTab option = selectedTab(rect);
        // Two colours, as a site's icon: not redrawn in the text colour.
        const QColor orange(0xe0, 0x70, 0x20);
        const QColor blue(0x20, 0x40, 0xe0);
        QPixmap pixmap(16, 16);
        pixmap.fill(orange);
        {
            QPainter painter(&pixmap);
            painter.fillRect(QRect(0, 8, 16, 8), blue);
        }
        option.icon = QIcon(pixmap);
        QImage image = blankImage(rect.size());
        {
            QPainter painter(&image);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabLabel, &option, &painter);
        }
        bool foundOrange = false;
        bool foundBlue = false;
        for (const QColor &pixel : opaquePixels(image)) {
            foundOrange = foundOrange || near(pixel, orange);
            foundBlue = foundBlue || near(pixel, blue);
        }
        QVERIFY(foundOrange);
        QVERIFY(foundBlue);
    }

    void closeIndicatorShowsOnTheCurrentTabOnly()
    {
        QStyleOption option;
        option.rect = QRect(0, 0, 16, 16);
        option.state = QStyle::State_Enabled | QStyle::State_Selected;
        QImage shown = blankImage(option.rect.size());
        {
            QPainter painter(&shown);
            QApplication::style()->drawPrimitive(QStyle::PE_IndicatorTabClose, &option, &painter);
        }
        QVERIFY(!isTransparent(shown));

        option.state = QStyle::State_Enabled;
        QImage hidden = blankImage(option.rect.size());
        {
            QPainter painter(&hidden);
            QApplication::style()->drawPrimitive(QStyle::PE_IndicatorTabClose, &option, &painter);
        }
        QVERIFY(isTransparent(hidden));
    }

    void pushButtonsHaveNoFocusRing()
    {
        QPushButton button(QStringLiteral("OK"));
        button.ensurePolished();
        QVERIFY(!button.testAttribute(Qt::WA_MacShowFocusRect));
    }

    void sidebarTreeIsKnownByItsClassName()
    {
        SidebarTree tree;
        QVERIFY(tree.inherits("mirantepages::SidebarTree"));

        // The style leaves the sidebar's rows to the tree, and draws them for
        // other views.
        QStyleOptionViewItem option;
        option.rect = QRect(0, 0, 40, 20);
        option.state = QStyle::State_Enabled | QStyle::State_Selected;
        QImage image = blankImage(option.rect.size());
        {
            QPainter painter(&image);
            QApplication::style()->drawPrimitive(QStyle::PE_PanelItemViewRow, &option, &painter, &tree);
            QApplication::style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, &painter, &tree);
        }
        QVERIFY(isTransparent(image));
    }

    void colourDotsAreKnown()
    {
        QVERIFY(isColourDot(colourDot(Qt::red)));
        QVERIFY(!isColourDot(lineIcon(QStringLiteral("filter"))));
        QVERIFY(!isColourDot(QIcon()));
    }

    void lineIconsLoad_data()
    {
        QTest::addColumn<QString>("name");
        for (const char *name : {"filter", "expand-all", "collapse-all", "inbox", "page", "note", "unknown"})
            QTest::newRow(name) << QString::fromLatin1(name);
    }

    void lineIconsLoad()
    {
        QFETCH(QString, name);
        const QIcon icon = lineIcon(name);
        QVERIFY(!icon.isNull());
        QImage image = icon.pixmap(QSize(16, 16), 1.0).toImage();
        QVERIFY(!image.isNull());
        QVERIFY(!isTransparent(image));
    }

    void selectionShownIsAFlagOfTheBar()
    {
        QTabBar bar;
        QVERIFY(tabbar::selectionShown(&bar));
        tabbar::setSelectionShown(&bar, false);
        QVERIFY(!tabbar::selectionShown(&bar));
        tabbar::setSelectionShown(&bar, true);
        QVERIFY(tabbar::selectionShown(&bar));
    }

    void mix()
    {
        const QColor black(0, 0, 0);
        const QColor white(255, 255, 255);
        QCOMPARE(tints::mix(black, white, 0.0), black);
        QCOMPARE(tints::mix(black, white, 1.0), white);
        QVERIFY(near(tints::mix(black, white, 0.5), QColor(128, 128, 128), 1));
        QVERIFY(near(tints::mix(QColor(200, 100, 0), QColor(0, 100, 200), 0.25), QColor(150, 100, 50), 1));
    }

    void tintHeaderMixesIntoTheApplicationWindow()
    {
        const QColor colour(0xd0, 0x30, 0x30);
        QWidget parent;
        QWidget header(&parent);
        tints::tintHeader(&header, tints::itemStripStrength, colour);
        const QColor light = tints::mix(QApplication::palette().color(QPalette::Window), colour, 0.12);
        QCOMPARE(header.palette().color(QPalette::Window), light);
        QVERIFY(header.autoFillBackground());
        QCOMPARE(header.backgroundRole(), QPalette::Window);

        // Again: the tint replaces the last one instead of adding to it.
        tints::tintHeader(&header, tints::itemStripStrength, colour);
        QCOMPARE(header.palette().color(QPalette::Window), light);

        // After a change to a dark palette, tinting again follows it.
        QApplication::setPalette(darkPalette());
        tints::tintHeader(&header, tints::itemStripStrength, colour);
        const QColor dark = tints::mix(QColor(0x1e, 0x1e, 0x1e), colour, 0.12);
        QCOMPARE(header.palette().color(QPalette::Window), dark);
        QVERIFY(dark.lightness() < light.lightness());
    }

    void tintHeaderWithoutColourUsesTheHighlight()
    {
        QWidget header;
        tints::tintHeader(&header, 0.2, QColor());
        const QPalette app = QApplication::palette();
        QCOMPARE(header.palette().color(QPalette::Window),
                 tints::mix(app.color(QPalette::Window), app.color(QPalette::Highlight), 0.2));
    }

    void problemColours()
    {
        QCOMPARE(tints::problemFill(), QColor(0xf2, 0xb8, 0x3a));
        QCOMPARE(tints::problemText(), QColor(0x3d, 0x2a, 0x00));
        QVERIFY(tints::problemText().lightness() < tints::problemFill().lightness());
    }

    void tabGroupColourFollowsThePalette()
    {
        QPalette light;
        light.setColor(QPalette::Window, QColor(0xf0, 0xf0, 0xf0));
        QCOMPARE(tints::tabGroupColour(QStringLiteral("blue"), light),
                 QColor(tabgroupcolours::hex(QStringLiteral("blue"), false)));
        QCOMPARE(tints::tabGroupColour(QStringLiteral("blue"), darkPalette()),
                 QColor(tabgroupcolours::hex(QStringLiteral("blue"), true)));
        QCOMPARE(tints::tabGroupColour(QStringLiteral("no such colour"), light),
                 QColor(tabgroupcolours::hex(QStringLiteral("no such colour"), false)));
    }
};

QTEST_MAIN(TestAppStyle)
#include "tst_app_style.moc"
