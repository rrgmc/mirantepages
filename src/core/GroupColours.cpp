// Adapted from mirante-core src/core/GroupColours.cpp.
#include "core/GroupColours.h"

#include "core/Entities.h"
#include "core/Model.h"

#include <QByteArray>
#include <QHash>

#include <algorithm>
#include <cmath>

namespace mirantepages {

namespace groupcolours {

const QStringList &palette()
{
    // Mirante's palette, unchanged, so both apps give a group the same colour.
    // Medium colours, far enough apart to tell groups apart. Mixed lightly into
    // the window colour, each gives a tint that keeps text readable in light
    // and dark palettes.
    static const QStringList colours{
        QStringLiteral("#3b82f6"),   // blue
        QStringLiteral("#14b8a6"),   // teal
        QStringLiteral("#8b5cf6"),   // violet
        QStringLiteral("#22c55e"),   // green
        QStringLiteral("#ec4899"),   // pink
        QStringLiteral("#eab308"),   // yellow
        QStringLiteral("#06b6d4"),   // cyan
        QStringLiteral("#6366f1"),   // indigo
    };
    return colours;
}

bool isValid(const QString &text)
{
    if (text.size() != 7 || text.at(0) != QLatin1Char('#'))
        return false;
    for (int i = 1; i < 7; ++i) {
        const QChar c = text.at(i);
        const bool hex = (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || (c >= QLatin1Char('a') && c <= QLatin1Char('f')) || (c >= QLatin1Char('A') && c <= QLatin1Char('F'));
        if (!hex)
            return false;
    }
    return true;
}

QString fallback(const QString &groupId)
{
    // FNV-1a over the UTF-8 bytes. qHash() is seeded per run, so it would not
    // give the same colour on every device.
    quint32 hash = 2166136261u;
    for (const char byte : groupId.toLower().toUtf8()) {
        hash ^= quint8(byte);
        hash *= 16777619u;
    }
    return palette().at(int(hash % quint32(palette().size())));
}

QString of(const Group &group)
{
    return isValid(group.colour) ? group.colour.toLower() : fallback(group.id);
}

QString ofTabGroup(const Model &model, const QString &tabGroupId)
{
    const Task *task = model.taskOfTabGroup(tabGroupId);
    const Project *project = task ? model.project(task->projectId) : nullptr;
    const Group *group = project ? model.group(project->groupId) : nullptr;
    return group ? of(*group) : QString();
}

} // namespace groupcolours

namespace tabgroupcolours {

namespace {

struct Colours {
    QString light;
    QString dark;
};

// Chrome's tab group colours: the colour of a tab group's chip and line in
// the tab strip, from gfx::kTabGroup<Name>LightMode and DarkMode in
// Chromium's chrome/browser/ui/color/tab_group_color_ids.h. Chrome picks one
// of the two by how dark the tab strip is.
// A "#rrggbb" colour's hue in degrees, saturation and value, from 0 to 1,
// as HSV gives them. Core code has no QColor.
struct Hsv {
    double hue = 0;
    double saturation = 0;
    double value = 0;
};

Hsv hsvOf(const QString &hex)
{
    const double r = hex.mid(1, 2).toInt(nullptr, 16) / 255.0;
    const double g = hex.mid(3, 2).toInt(nullptr, 16) / 255.0;
    const double b = hex.mid(5, 2).toInt(nullptr, 16) / 255.0;
    const double max = std::max({r, g, b});
    const double range = max - std::min({r, g, b});
    Hsv hsv;
    hsv.value = max;
    hsv.saturation = max > 0 ? range / max : 0;
    if (range > 0) {
        if (max == r)
            hsv.hue = 60 * std::fmod((g - b) / range + 6, 6.0);
        else if (max == g)
            hsv.hue = 60 * ((b - r) / range + 2);
        else
            hsv.hue = 60 * ((r - g) / range + 4);
    }
    return hsv;
}

const QHash<QString, Colours> &table()
{
    static const QHash<QString, Colours> colours{
        {QStringLiteral("grey"), {QStringLiteral("#5f6369"), QStringLiteral("#dfe2e9")}},
        {QStringLiteral("blue"), {QStringLiteral("#436bd7"), QStringLiteral("#a8bcff")}},
        {QStringLiteral("red"), {QStringLiteral("#db1b2b"), QStringLiteral("#ff928b")}},
        {QStringLiteral("yellow"), {QStringLiteral("#ffd036"), QStringLiteral("#ffdd7a")}},
        {QStringLiteral("green"), {QStringLiteral("#188129"), QStringLiteral("#87eb84")}},
        {QStringLiteral("pink"), {QStringLiteral("#c809a8"), QStringLiteral("#ff96de")}},
        {QStringLiteral("purple"), {QStringLiteral("#9d39f3"), QStringLiteral("#cb93ff")}},
        {QStringLiteral("cyan"), {QStringLiteral("#007b83"), QStringLiteral("#88e3eb")}},
        {QStringLiteral("orange"), {QStringLiteral("#ff9436"), QStringLiteral("#ffb379")}},
    };
    return colours;
}

} // namespace

const QStringList &names()
{
    // Chrome's order, as in its tab group editor.
    static const QStringList list{
        QStringLiteral("grey"),  QStringLiteral("blue"),   QStringLiteral("red"),
        QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("pink"),
        QStringLiteral("purple"), QStringLiteral("cyan"),  QStringLiteral("orange"),
    };
    return list;
}

bool isKnown(const QString &name)
{
    return table().contains(name);
}

QString hex(const QString &colour, bool dark)
{
    if (groupcolours::isValid(colour))
        return colour.toLower();
    const auto it = table().constFind(colour);
    const Colours &colours = it != table().constEnd() ? it.value() : table().value(QStringLiteral("grey"));
    return dark ? colours.dark : colours.light;
}

QString chromeName(const QString &colour)
{
    if (isKnown(colour))
        return colour;
    if (!groupcolours::isValid(colour))
        return QStringLiteral("grey");
    // Colours with little saturation, and very dark ones, are grey. Others
    // take the Chrome colour of the nearest hue, by its light-mode value.
    const Hsv wanted = hsvOf(colour);
    if (wanted.saturation < 0.2 || wanted.value < 0.2)
        return QStringLiteral("grey");
    QString best = QStringLiteral("grey");
    double bestDistance = 361;
    for (const QString &name : names()) {
        if (name == QLatin1String("grey"))
            continue;
        const double difference = std::fabs(wanted.hue - hsvOf(table().value(name).light).hue);
        const double distance = std::min(difference, 360 - difference);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = name;
        }
    }
    return best;
}

} // namespace tabgroupcolours

} // namespace mirantepages
