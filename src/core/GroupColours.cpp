// Adapted from mirante-core src/core/GroupColours.cpp.
#include "core/GroupColours.h"

#include "core/Entities.h"
#include "core/Model.h"

#include <QByteArray>
#include <QHash>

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

QString hex(const QString &name, bool dark)
{
    const auto it = table().constFind(name);
    const Colours &colours = it != table().constEnd() ? it.value() : table().value(QStringLiteral("grey"));
    return dark ? colours.dark : colours.light;
}

} // namespace tabgroupcolours

} // namespace mirantepages
