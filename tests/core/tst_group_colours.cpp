// Adapted from mirante-core tests/core/tst_group_colours.cpp.
//
// Tests groupcolours: valid colours, the palette fallback by id, and the
// colour of a tab group's group. Tests tabgroupcolours: Chrome's names and
// their light and dark colours.
#include "core/GroupColours.h"

#include "core/Model.h"

#include <QSet>
#include <QTest>

using namespace mirantepages;

namespace {

Group makeGroup(const QString &id, const QString &colour = QString())
{
    Group group;
    group.id = id;
    group.name = id;
    group.colour = colour;
    return group;
}

} // namespace

class TestGroupColours : public QObject {
    Q_OBJECT

private slots:
    void paletteIsValidAndDistinct()
    {
        const QStringList &palette = groupcolours::palette();
        QCOMPARE(palette.size(), 8);
        QCOMPARE(QSet<QString>(palette.begin(), palette.end()).size(), palette.size());
        for (const QString &colour : palette) {
            QVERIFY2(groupcolours::isValid(colour), qPrintable(colour));
            QCOMPARE(colour, colour.toLower());
        }
    }

    void isValid_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("valid");
        QTest::newRow("lower") << "#3b82f6" << true;
        QTest::newRow("upper") << "#3B82F6" << true;
        QTest::newRow("empty") << "" << false;
        QTest::newRow("no hash") << "3b82f6" << false;
        QTest::newRow("short") << "#fff" << false;
        QTest::newRow("name") << "red" << false;
        QTest::newRow("not hex") << "#3b82fg" << false;
        QTest::newRow("alpha") << "#ff3b82f6" << false;
    }

    void isValid()
    {
        QFETCH(QString, text);
        QFETCH(bool, valid);
        QCOMPARE(groupcolours::isValid(text), valid);
    }

    // The fallback depends only on the id, so it is the same on every device
    // and every run. These values are Mirante's: both apps give a group the
    // same colour.
    void fallbackIsStable()
    {
        const QString id = QStringLiteral("6d1b9bb9-f4c3-5677-a4e1-683ba618d4c7");
        QCOMPARE(groupcolours::fallback(id), groupcolours::fallback(id));
        QCOMPARE(groupcolours::fallback(id), groupcolours::fallback(id.toUpper()));
        QVERIFY(groupcolours::palette().contains(groupcolours::fallback(id)));
        QCOMPARE(groupcolours::fallback(id), QStringLiteral("#14b8a6"));
        QCOMPARE(groupcolours::fallback(QStringLiteral("80314e00-c02f-5f8b-977f-0756b76406ea")),
                 QStringLiteral("#8b5cf6"));
    }

    void fallbackSpreadsOverThePalette()
    {
        QSet<QString> seen;
        for (int i = 0; i < 200; ++i)
            seen.insert(groupcolours::fallback(QStringLiteral("group-%1").arg(i)));
        QCOMPARE(seen.size(), groupcolours::palette().size());
    }

    void ofUsesOwnColourOrFallback()
    {
        QCOMPARE(groupcolours::of(makeGroup(QStringLiteral("g-1"), QStringLiteral("#AABBCC"))),
                 QStringLiteral("#aabbcc"));
        QCOMPARE(groupcolours::of(makeGroup(QStringLiteral("g-1"))), groupcolours::fallback(QStringLiteral("g-1")));
        // An invalid colour, perhaps from a newer version, falls back too.
        QCOMPARE(groupcolours::of(makeGroup(QStringLiteral("g-1"), QStringLiteral("red"))),
                 groupcolours::fallback(QStringLiteral("g-1")));
    }

    void ofTabGroup()
    {
        ModelData data;
        data.groups = {makeGroup(QStringLiteral("g-1"), QStringLiteral("#123456"))};
        Project project;
        project.id = QStringLiteral("p-1");
        project.groupId = QStringLiteral("g-1");
        data.projects = {project};
        TabGroup tabGroup;
        tabGroup.id = QStringLiteral("tg-1");
        Task task;
        task.id = QStringLiteral("t-1");
        task.projectId = project.id;
        task.tabGroups = {tabGroup};
        // A task whose project is unknown.
        Task orphan;
        orphan.id = QStringLiteral("t-2");
        orphan.projectId = QStringLiteral("unknown");
        TabGroup orphanGroup;
        orphanGroup.id = QStringLiteral("tg-2");
        orphan.tabGroups = {orphanGroup};
        data.tasks = {task, orphan};

        Model model;
        model.reset(std::move(data));
        QCOMPARE(groupcolours::ofTabGroup(model, QStringLiteral("tg-1")), QStringLiteral("#123456"));
        QVERIFY(groupcolours::ofTabGroup(model, QStringLiteral("unknown")).isEmpty());
        QVERIFY(groupcolours::ofTabGroup(model, QStringLiteral("tg-2")).isEmpty());

        // The colour follows the group.
        model.setGroup(makeGroup(QStringLiteral("g-1"), QStringLiteral("#654321")));
        QCOMPARE(groupcolours::ofTabGroup(model, QStringLiteral("tg-1")), QStringLiteral("#654321"));
        // A group without a colour gives its fallback.
        model.setGroup(makeGroup(QStringLiteral("g-1")));
        QCOMPARE(groupcolours::ofTabGroup(model, QStringLiteral("tg-1")),
                 groupcolours::fallback(QStringLiteral("g-1")));
    }

    void chromeNames()
    {
        QCOMPARE(tabgroupcolours::names(),
                 (QStringList{QStringLiteral("grey"), QStringLiteral("blue"), QStringLiteral("red"),
                              QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("pink"),
                              QStringLiteral("purple"), QStringLiteral("cyan"), QStringLiteral("orange")}));
        for (const QString &name : tabgroupcolours::names())
            QVERIFY2(tabgroupcolours::isKnown(name), qPrintable(name));
        QVERIFY(!tabgroupcolours::isKnown(QStringLiteral("magenta")));
        QVERIFY(!tabgroupcolours::isKnown(QStringLiteral("Blue")));
        QVERIFY(!tabgroupcolours::isKnown(QString()));
    }

    // Every name has a valid colour in light and dark, and they differ.
    void everyNameHasLightAndDark()
    {
        QSet<QString> light;
        QSet<QString> dark;
        for (const QString &name : tabgroupcolours::names()) {
            const QString l = tabgroupcolours::hex(name, false);
            const QString d = tabgroupcolours::hex(name, true);
            QVERIFY2(groupcolours::isValid(l), qPrintable(name));
            QVERIFY2(groupcolours::isValid(d), qPrintable(name));
            QCOMPARE(l, l.toLower());
            QCOMPARE(d, d.toLower());
            QVERIFY2(l != d, qPrintable(name));
            light.insert(l);
            dark.insert(d);
        }
        QCOMPARE(light.size(), tabgroupcolours::names().size());
        QCOMPARE(dark.size(), tabgroupcolours::names().size());
    }

    // Chromium's gfx::kTabGroup<Name>LightMode and DarkMode.
    void chromeValues_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("light");
        QTest::addColumn<QString>("dark");
        QTest::newRow("grey") << "grey" << "#5f6369" << "#dfe2e9";
        QTest::newRow("blue") << "blue" << "#436bd7" << "#a8bcff";
        QTest::newRow("red") << "red" << "#db1b2b" << "#ff928b";
        QTest::newRow("yellow") << "yellow" << "#ffd036" << "#ffdd7a";
        QTest::newRow("green") << "green" << "#188129" << "#87eb84";
        QTest::newRow("pink") << "pink" << "#c809a8" << "#ff96de";
        QTest::newRow("purple") << "purple" << "#9d39f3" << "#cb93ff";
        QTest::newRow("cyan") << "cyan" << "#007b83" << "#88e3eb";
        QTest::newRow("orange") << "orange" << "#ff9436" << "#ffb379";
    }

    void chromeValues()
    {
        QFETCH(QString, name);
        QFETCH(QString, light);
        QFETCH(QString, dark);
        QCOMPARE(tabgroupcolours::hex(name, false), light);
        QCOMPARE(tabgroupcolours::hex(name, true), dark);
    }

    void unknownNameGivesGrey()
    {
        QCOMPARE(tabgroupcolours::hex(QStringLiteral("magenta"), false),
                 tabgroupcolours::hex(QStringLiteral("grey"), false));
        QCOMPARE(tabgroupcolours::hex(QStringLiteral("magenta"), true),
                 tabgroupcolours::hex(QStringLiteral("grey"), true));
        QCOMPARE(tabgroupcolours::hex(QString(), false), tabgroupcolours::hex(QStringLiteral("grey"), false));
    }

    // A tab group may have any "#rrggbb" colour, the same in light and dark.
    void customColourGivesItself()
    {
        QCOMPARE(tabgroupcolours::hex(QStringLiteral("#12AB34"), false), QStringLiteral("#12ab34"));
        QCOMPARE(tabgroupcolours::hex(QStringLiteral("#12ab34"), true), QStringLiteral("#12ab34"));
    }

    void chromeName_data()
    {
        QTest::addColumn<QString>("colour");
        QTest::addColumn<QString>("name");
        QTest::newRow("known name") << "cyan" << "cyan";
        QTest::newRow("unknown name") << "magenta" << "grey";
        QTest::newRow("empty") << "" << "grey";
        QTest::newRow("red") << "#ff0000" << "red";
        QTest::newRow("upper case") << "#FF0000" << "red";
        QTest::newRow("orange") << "#ff8800" << "orange";
        QTest::newRow("yellow") << "#eecc22" << "yellow";
        QTest::newRow("green") << "#22c55e" << "green";
        QTest::newRow("teal") << "#14b8a6" << "cyan";
        QTest::newRow("blue") << "#3b82f6" << "blue";
        QTest::newRow("violet") << "#8b5cf6" << "purple";
        QTest::newRow("pink") << "#ec4899" << "pink";
        QTest::newRow("light grey") << "#d0d0d0" << "grey";
        QTest::newRow("almost black") << "#201010" << "grey";
    }

    void chromeName()
    {
        QFETCH(QString, colour);
        QFETCH(QString, name);
        QCOMPARE(tabgroupcolours::chromeName(colour), name);
    }

    // Each Chrome colour's own values give its own name back.
    void chromeNameOfChromeValues()
    {
        for (const QString &name : tabgroupcolours::names()) {
            QCOMPARE(tabgroupcolours::chromeName(tabgroupcolours::hex(name, false)), name);
        }
    }
};

QTEST_GUILESS_MAIN(TestGroupColours)
#include "tst_group_colours.moc"
