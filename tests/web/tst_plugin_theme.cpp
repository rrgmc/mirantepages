// Tests themeStyleSheet(), the style kit's theme-1.css: the palette's colours
// as --mp-* properties, color-scheme from the window colour, the font's
// family and size in CSS pixels, and families CSS cannot name or that could
// end the declaration left out. See docs/plugins.md#the-style-kit.
#include "web/PluginTheme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QRegularExpression>
#include <QTest>

using namespace mirantepages;

namespace {

QPalette palette(const QColor &window, const QColor &text, const QColor &highlight)
{
    QPalette p;
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(group, QPalette::Window, window);
        p.setColor(group, QPalette::WindowText, text);
        p.setColor(group, QPalette::Base, window);
        p.setColor(group, QPalette::Text, text);
        p.setColor(group, QPalette::Highlight, highlight);
        p.setColor(group, QPalette::HighlightedText, QColor(Qt::white));
    }
    return p;
}

QPalette light() { return palette(QColor(0xff, 0xff, 0xff), QColor(0x11, 0x11, 0x11), QColor(0x2f, 0x6f, 0xde)); }
QPalette dark() { return palette(QColor(0x1e, 0x1e, 0x1e), QColor(0xee, 0xee, 0xee), QColor(0x0a, 0x84, 0xff)); }

// The value of one property, or a null string when it is missing.
QString cssValue(const QByteArray &css, const QString &name)
{
    const QRegularExpression line(QStringLiteral("^\\s*%1:\\s*(.*);$").arg(QRegularExpression::escape(name)),
                                  QRegularExpression::MultilineOption);
    const QRegularExpressionMatch match = line.match(QString::fromUtf8(css));
    return match.hasMatch() ? match.captured(1) : QString();
}

QFont pointFont(const QString &family, qreal points)
{
    QFont font(family);
    font.setPointSizeF(points);
    return font;
}

} // namespace

class TestPluginTheme : public QObject {
    Q_OBJECT

private slots:
    void namesAreVersioned()
    {
        QCOMPARE(plugins::kThemeStyleSheet, QStringLiteral("_mirante/theme-1.css"));
        QCOMPARE(plugins::kUiStyleSheet, QStringLiteral("_mirante/ui-1.css"));
    }

    void paletteColours()
    {
        const QByteArray css = plugins::themeStyleSheet(light(), pointFont(QStringLiteral("Arial"), 10), 96);
        QVERIFY(css.startsWith("/*"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-window")), QStringLiteral("#ffffff"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-window-text")), QStringLiteral("#111111"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-highlight")), QStringLiteral("#2f6fde"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-highlighted-text")), QStringLiteral("#ffffff"));
        // AppStyle's flat fills: the text colour, mostly transparent.
        QCOMPARE(cssValue(css, QStringLiteral("--mp-hover")), QStringLiteral("rgba(17, 17, 17, 0.071)"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-pressed")), QStringLiteral("rgba(17, 17, 17, 0.141)"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-problem")), QStringLiteral("#f2b83a"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-radius")), QStringLiteral("5px"));
        // Every token the guide lists is there.
        for (const char *name : {"base", "alternate-base", "text", "secondary-text", "button", "button-text", "link",
                                 "sidebar", "separator", "field-border", "selected-soft", "problem-text",
                                 "font-family", "font-size", "space-1", "space-2", "space-3", "space-4", "space-5"})
            QVERIFY2(!cssValue(css, QStringLiteral("--mp-") + QLatin1String(name)).isEmpty(), name);
    }

    void colourSchemeFollowsTheWindow()
    {
        const QFont font = pointFont(QStringLiteral("Arial"), 10);
        const QByteArray lightCss = plugins::themeStyleSheet(light(), font, 96);
        QCOMPARE(cssValue(lightCss, QStringLiteral("color-scheme")), QStringLiteral("light"));
        QCOMPARE(cssValue(lightCss, QStringLiteral("--mp-scheme")), QStringLiteral("light"));
        const QByteArray darkCss = plugins::themeStyleSheet(dark(), font, 96);
        QCOMPARE(cssValue(darkCss, QStringLiteral("color-scheme")), QStringLiteral("dark"));
        QCOMPARE(cssValue(darkCss, QStringLiteral("--mp-window")), QStringLiteral("#1e1e1e"));
    }

    void fontSize()
    {
        // Points at the screen's logical DPI: 13 pt on macOS's 72 is 13 px,
        // 9 pt on Windows' 96 is 12 px.
        QCOMPARE(cssValue(plugins::themeStyleSheet(light(), pointFont(QStringLiteral("Arial"), 13), 72),
                          QStringLiteral("--mp-font-size")),
                 QStringLiteral("13px"));
        QCOMPARE(cssValue(plugins::themeStyleSheet(light(), pointFont(QStringLiteral("Arial"), 9), 96),
                          QStringLiteral("--mp-font-size")),
                 QStringLiteral("12px"));
        QFont pixels(QStringLiteral("Arial"));
        pixels.setPixelSize(15);
        QCOMPARE(cssValue(plugins::themeStyleSheet(light(), pixels, 96), QStringLiteral("--mp-font-size")),
                 QStringLiteral("15px"));
    }

    void fontFamily_data()
    {
        QTest::addColumn<QString>("family");
        QTest::addColumn<bool>("named");
        QTest::newRow("plain") << "Segoe UI" << true;
        QTest::newRow("hyphen") << "Noto-Sans" << true;
        QTest::newRow("macOS's hidden name") << ".AppleSystemUIFont" << false;
        QTest::newRow("ends the declaration") << "Foo; } body { color: red" << false;
        QTest::newRow("quote") << "Foo\"Bar" << false;
    }

    void fontFamily()
    {
        QFETCH(QString, family);
        QFETCH(bool, named);
        const QString value = cssValue(plugins::themeStyleSheet(light(), pointFont(family, 10), 96),
                                       QStringLiteral("--mp-font-family"));
        QVERIFY(value.endsWith(QStringLiteral("sans-serif")));
        QVERIFY(value.contains(QStringLiteral("system-ui")));
        QCOMPARE(value.startsWith(QLatin1Char('"') + family + QLatin1Char('"')), named);
        QVERIFY(!value.contains(QLatin1Char(';')));
        QVERIFY(!value.contains(QLatin1Char('}')));
    }

    void fromTheApplication()
    {
        const QPalette original = QApplication::palette();
        QApplication::setPalette(dark());
        const QByteArray css = plugins::themeStyleSheet();
        QApplication::setPalette(original);
        QCOMPARE(cssValue(css, QStringLiteral("color-scheme")), QStringLiteral("dark"));
        QCOMPARE(cssValue(css, QStringLiteral("--mp-highlight")), QStringLiteral("#0a84ff"));
    }
};

QTEST_MAIN(TestPluginTheme)
#include "tst_plugin_theme.moc"
