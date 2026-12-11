#include "web/PluginTheme.h"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QPalette>
#include <QRegularExpression>
#include <QScreen>
#include <QStringList>

#include <cmath>
#include <utility>

namespace mirantepages::plugins {

namespace {

// Most values below are the app's own, so plugin pages match it: AppStyle's
// corner radius and flat fills, the sidebar's grey, the open row and the
// warning bar's amber (src/ui/AppStyle.cpp, src/ui/Sidebar.cpp,
// src/ui/Tints.cpp). The separator and field border are the kit's own.
constexpr int kRadius = 5;
constexpr int kHoverAlpha = 18;
constexpr int kPressedAlpha = 36;
constexpr qreal kSidebarStrength = 0.04;
constexpr qreal kSeparatorStrength = 0.14;
constexpr qreal kFieldBorderStrength = 0.24;
constexpr qreal kSelectedSoftStrength = 0.22;   // the sidebar's open row
const QColor kProblem(0xf2, 0xb8, 0x3a);
const QColor kProblemText(0x3d, 0x2a, 0x00);

// The fonts after the app's own: the system's interface font on each system.
const char kFallbackFonts[] = "system-ui, -apple-system, \"Segoe UI\", Ubuntu, \"Noto Sans\", sans-serif";

QColor mix(const QColor &base, const QColor &colour, qreal amount)
{
    return QColor::fromRgbF(float(base.redF() + (colour.redF() - base.redF()) * amount),
                            float(base.greenF() + (colour.greenF() - base.greenF()) * amount),
                            float(base.blueF() + (colour.blueF() - base.blueF()) * amount));
}

QString css(const QColor &colour)
{
    if (colour.alpha() == 255)
        return colour.name(QColor::HexRgb);
    return QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(colour.red())
        .arg(colour.green())
        .arg(colour.blue())
        .arg(QString::number(colour.alphaF(), 'f', 3));
}

QColor withAlpha(QColor colour, int alpha)
{
    colour.setAlpha(alpha);
    return colour;
}

// The app's font family, quoted, when CSS can name it. macOS names its
// interface font ".AppleSystemUIFont", which CSS cannot; system-ui is that
// font. Only plain names are written, so nothing can end the declaration.
QString fontFamilies(const QFont &font)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9 _-]{0,62}$"));
    const QString family = font.family();
    const QString fallback = QString::fromLatin1(kFallbackFonts);
    if (!plain.match(family).hasMatch())
        return fallback;
    return QStringLiteral("\"%1\", %2").arg(family, fallback);
}

int fontPixels(const QFont &font, qreal logicalDpi)
{
    if (font.pixelSize() > 0)
        return font.pixelSize();
    const qreal dpi = logicalDpi > 0 ? logicalDpi : 96.0;
    const qreal points = font.pointSizeF() > 0 ? font.pointSizeF() : 10.0;
    return qMax(9, int(std::lround(points * dpi / 72.0)));
}

} // namespace

QByteArray themeStyleSheet(const QPalette &palette, const QFont &font, qreal logicalDpi)
{
    const auto colour = [&palette](QPalette::ColorRole role) {
        return palette.color(QPalette::Active, role);
    };
    const QColor window = colour(QPalette::Window);
    const QColor windowText = colour(QPalette::WindowText);
    const QColor base = colour(QPalette::Base);
    const QColor text = colour(QPalette::Text);
    const QColor highlight = colour(QPalette::Highlight);
    const bool dark = window.lightness() < 128;

    const QList<std::pair<const char *, QString>> tokens = {
        {"window", css(window)},
        {"window-text", css(windowText)},
        {"base", css(base)},
        {"alternate-base", css(colour(QPalette::AlternateBase))},
        {"text", css(text)},
        {"secondary-text", css(colour(QPalette::PlaceholderText))},
        {"button", css(colour(QPalette::Button))},
        {"button-text", css(colour(QPalette::ButtonText))},
        {"highlight", css(highlight)},
        {"highlighted-text", css(colour(QPalette::HighlightedText))},
        {"link", css(colour(QPalette::Link))},
        {"hover", css(withAlpha(windowText, kHoverAlpha))},
        {"pressed", css(withAlpha(windowText, kPressedAlpha))},
        {"sidebar", css(mix(window, windowText, kSidebarStrength))},
        {"separator", css(mix(window, windowText, kSeparatorStrength))},
        {"field-border", css(mix(base, text, kFieldBorderStrength))},
        {"selected-soft", css(mix(window, highlight, kSelectedSoftStrength))},
        {"problem", css(kProblem)},
        {"problem-text", css(kProblemText)},
        {"font-family", fontFamilies(font)},
        {"font-size", QStringLiteral("%1px").arg(fontPixels(font, logicalDpi))},
        {"radius", QStringLiteral("%1px").arg(kRadius)},
        {"space-1", QStringLiteral("4px")},
        {"space-2", QStringLiteral("8px")},
        {"space-3", QStringLiteral("12px")},
        {"space-4", QStringLiteral("16px")},
        {"space-5", QStringLiteral("24px")},
    };

    QStringList lines;
    lines << QStringLiteral("/* Mirante Pages style kit, theme 1: the app's colours, font and sizes, made "
                            "when the page asked. See docs/plugins.md#the-style-kit. */")
          << QStringLiteral(":root {")
          << QStringLiteral("  color-scheme: %1;").arg(dark ? QStringLiteral("dark") : QStringLiteral("light"))
          << QStringLiteral("  --mp-scheme: %1;").arg(dark ? QStringLiteral("dark") : QStringLiteral("light"));
    for (const auto &[name, value] : tokens)
        lines << QStringLiteral("  --mp-%1: %2;").arg(QLatin1String(name), value);
    lines << QStringLiteral("}") << QString();
    return lines.join(QLatin1Char('\n')).toUtf8();
}

QByteArray themeStyleSheet()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    return themeStyleSheet(QGuiApplication::palette(), QGuiApplication::font(),
                           screen ? screen->logicalDotsPerInch() : 96.0);
}

} // namespace mirantepages::plugins
