#pragma once

#include <QByteArray>
#include <QString>

class QFont;
class QPalette;

namespace mirantepages::plugins {

// The style kit's files under /_mirante/, which archives cannot use. See
// docs/plugins.md#the-style-kit and decision 0080. The number is the kit's
// version: a change that breaks pages gets a new name, and the old one stays.
inline const QString kThemeStyleSheet = QStringLiteral("_mirante/theme-1.css");
inline const QString kUiStyleSheet = QStringLiteral("_mirante/ui-1.css");

// theme-1.css: CSS custom properties from a palette and a font, and the
// page's color-scheme. logicalDpi turns the font's points into CSS pixels.
QByteArray themeStyleSheet(const QPalette &palette, const QFont &font, qreal logicalDpi);
// The same, from the application's palette and font and the primary
// screen's logical DPI, as they are now.
QByteArray themeStyleSheet();

} // namespace mirantepages::plugins
