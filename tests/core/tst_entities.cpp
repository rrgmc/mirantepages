// Adapted from mirante-core tests/core/tst_entities.cpp.
// fromJson and toJson of every entity: defaults, unknown and wrong-type
// fields kept, unusable data reported, and round trips.
#include "core/Entities.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

using namespace mirantepages;

// URLs in the JSON below write "/" as "\/", because moc reads "//" in a
// multi-line raw string as the start of a comment. Colours with '#' are set
// through QJsonObject, because moc misreads a '#' in a raw string.

namespace {

QJsonObject parse(const char *text)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(QByteArray(text), &error);
    if (error.error != QJsonParseError::NoError)
        qFatal("bad test JSON: %s", qPrintable(error.errorString()));
    return document.object();
}

template <typename T>
QJsonObject roundTrip(const QJsonObject &json)
{
    QString error;
    const auto entity = T::fromJson(json, &error);
    if (!entity) {
        qWarning("fromJson failed: %s", qPrintable(error));
        return {};
    }
    return entity->toJson();
}

// Whether T::fromJson fails, both with and without an error pointer, and the
// error it gives.
template <typename T>
bool fails(const QJsonObject &json, QString *error)
{
    return !T::fromJson(json, error) && !T::fromJson(json);
}

const char *const FullTask = R"({
    "id": "t-1", "projectId": "p-1", "title": "Review MR 13500",
    "state": "done", "order": 4, "priority": 1,
    "tabGroups": [
        { "id": "tg-1", "name": "Review", "colour": "blue", "profile": "work",
          "items": [
            { "id": "i-1", "kind": "web", "title": "MR 13500",
              "config": { "url": "https:\/\/gitlab.example\/mr\/13500", "nested": { "a": [1, 2] } },
              "addedAt": "2026-12-01T10:00:00Z", "titleFromPage": true, "source": "extension",
              "futureField": { "keep": [true] } },
            { "id": "i-2", "kind": "markdown", "title": "Notes", "config": { "text": "Notes" },
              "addedAt": "2026-12-01T10:05:00.123Z", "profile": "personal" }
          ],
          "collapsed": true },
        { "id": "tg-2", "name": "Docs", "colour": "grey", "items": [] }
    ],
    "unknownTop": { "keep": "me" }
})";

} // namespace

class TestEntities : public QObject
{
    Q_OBJECT

private slots:
    // Profile

    void profileFields()
    {
        const QJsonObject json = parse(R"({ "id": "work", "name": "Work", "icon": 3 })");
        const auto profile = Profile::fromJson(json);
        QVERIFY(profile);
        QCOMPARE(profile->id, QStringLiteral("work"));
        QCOMPARE(profile->name, QStringLiteral("Work"));
        QCOMPARE(profile->extra, parse(R"({ "icon": 3 })"));
        QCOMPARE(profile->toJson(), json);

        const auto plain = Profile::fromJson(parse(R"({ "id": "default" })"));
        QVERIFY(plain);
        QCOMPARE(plain->toJson(), parse(R"({ "id": "default", "name": "" })"));
    }

    // Version 1.1.0's chromeVersion is dropped, so it goes at the next write
    // (decision 0058).
    void profileDropsItsChromeVersion()
    {
        const auto profile = Profile::fromJson(parse(R"({ "id": "work", "name": "Work", "chromeVersion": 150 })"));
        QVERIFY(profile);
        QVERIFY(profile->extra.isEmpty());
        QCOMPARE(profile->toJson(), parse(R"({ "id": "work", "name": "Work" })"));
    }

    // WorkspaceInfo

    void workspaceDefaults()
    {
        const auto info = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1" })"));
        QVERIFY(info);
        QVERIFY(info->name.isEmpty());
        QVERIFY(info->profiles.empty());
        QVERIFY(info->defaultProfile.isEmpty());
        QVERIFY(info->extra.isEmpty());
        QCOMPARE(info->toJson(), parse(R"({ "id": "w-1", "name": "", "profiles": [], "defaultProfile": "" })"));
    }

    void workspaceFields()
    {
        // schemaVersion is not the entity's business: it stays in extra.
        const QJsonObject json = parse(R"({ "id": "w-1", "name": "Sample", "schemaVersion": 1,
            "profiles": [ { "id": "default", "name": "Default" }, { "id": "work", "name": "Work" } ],
            "defaultProfile": "work" })");
        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QCOMPARE(info->name, QStringLiteral("Sample"));
        QCOMPARE(info->profiles.size(), std::size_t(2));
        QCOMPARE(info->profiles[0].id, QStringLiteral("default"));
        QCOMPARE(info->profiles[1].name, QStringLiteral("Work"));
        QCOMPARE(info->defaultProfile, QStringLiteral("work"));
        QCOMPARE(info->extra, parse(R"({ "schemaVersion": 1 })"));
        QCOMPARE(info->toJson(), json);
    }

    // Host icons are kept as stored, written only when there are some, and
    // looked up by host in lower case.
    void workspaceHostIcons()
    {
        const QJsonObject json = parse(R"({ "id": "w-1", "name": "", "profiles": [], "defaultProfile": "",
            "hostIcons": { "jira.example.com": "logo:jira", "odd.example.com": 7 } })");
        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QCOMPARE(info->hostIcon(QStringLiteral("Jira.Example.com")), QStringLiteral("logo:jira"));
        QVERIFY(info->hostIcon(QStringLiteral("odd.example.com")).isEmpty());
        QVERIFY(info->hostIcon(QStringLiteral("other.example.com")).isEmpty());
        QVERIFY(info->hostIcon(QString()).isEmpty());
        QCOMPARE(info->toJson(), json);

        WorkspaceInfo cleared = *info;
        cleared.hostIcons = {};
        QVERIFY(!cleared.toJson().contains(QStringLiteral("hostIcons")));
    }

    // A bad or repeated profile is skipped; the workspace stays usable.
    void workspaceSkipsBadProfiles()
    {
        const auto info = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1",
            "profiles": [ "default", { "name": "No id" }, { "id": "a", "name": "First" },
                          { "id": "a", "name": "Second" }, { "id": "b" } ],
            "defaultProfile": "missing" })"));
        QVERIFY(info);
        QCOMPARE(info->profiles.size(), std::size_t(2));
        QCOMPARE(info->profiles[0].id, QStringLiteral("a"));
        QCOMPARE(info->profiles[0].name, QStringLiteral("First"));
        QCOMPARE(info->profiles[1].id, QStringLiteral("b"));
        // The default profile is kept as stored, even when it names no profile.
        QCOMPARE(info->defaultProfile, QStringLiteral("missing"));
        QVERIFY(info->extra.isEmpty());
        // The skipped entries are kept, in the order read.
        QCOMPARE(info->otherProfiles,
                 parse(R"({ "a": [ "default", { "name": "No id" }, { "id": "a", "name": "Second" } ] })")
                     .value(QStringLiteral("a")).toArray());
    }

    // Unusable profile entries are written back unchanged, after the usable
    // ones.
    void workspaceWritesBadProfilesBack()
    {
        const QJsonObject json = parse(R"({ "id": "w-1", "name": "", "defaultProfile": "",
            "profiles": [ 7, { "id": "a", "name": "First" }, { "name": "No id", "x": [1] },
                          { "id": "a", "name": "Second" }, { "id": "" }, null, { "id": "b", "name": "" } ] })");
        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QCOMPARE(info->profiles.size(), std::size_t(2));
        QCOMPARE(info->otherProfiles.size(), qsizetype(5));
        const QJsonObject expected = parse(R"({ "id": "w-1", "name": "", "defaultProfile": "",
            "profiles": [ { "id": "a", "name": "First" }, { "id": "b", "name": "" },
                          7, { "name": "No id", "x": [1] }, { "id": "a", "name": "Second" }, { "id": "" },
                          null ] })");
        QCOMPARE(info->toJson(), expected);
        // Reading what was written gives the same workspace.
        const auto again = WorkspaceInfo::fromJson(info->toJson());
        QVERIFY(again);
        QCOMPARE(again->otherProfiles, info->otherProfiles);
        QVERIFY(*again == *info);
    }

    // Equality compares the JSON, so it includes the unusable entries.
    void workspaceEqualityIncludesBadProfiles()
    {
        const auto a = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1", "profiles": [ { "id": "a" }, 1 ] })"));
        const auto b = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1", "profiles": [ { "id": "a" }, 2 ] })"));
        const auto c = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1", "profiles": [ { "id": "a" }, 1 ] })"));
        QVERIFY(a && b && c);
        QVERIFY(*a != *b);
        QVERIFY(*a == *c);
    }

    // Workspace plugins

    // The plugin list round-trips, with updateUrl only when set and the
    // unknown fields of an entry kept.
    void workspacePlugins()
    {
        const QJsonObject json = parse(R"({ "id": "w-1", "name": "", "profiles": [], "defaultProfile": "",
            "plugins": [
                { "id": "notes-board", "name": "Notes board", "version": "1.3.0",
                  "updateUrl": "https:\/\/example.com\/notes-board\/", "future": { "keep": [1] } },
                { "id": "0-clock", "name": "Clock", "version": "2.0.0-beta.1+build.5" } ] })");
        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QCOMPARE(info->plugins.size(), std::size_t(2));
        const WorkspacePlugin &first = info->plugins[0];
        QCOMPARE(first.id, QStringLiteral("notes-board"));
        QCOMPARE(first.name, QStringLiteral("Notes board"));
        QCOMPARE(first.version, QStringLiteral("1.3.0"));
        QCOMPARE(first.updateUrl, QStringLiteral("https://example.com/notes-board/"));
        QCOMPARE(first.extra, parse(R"({ "future": { "keep": [1] } })"));
        QCOMPARE(info->plugins[1].id, QStringLiteral("0-clock"));
        QVERIFY(info->plugins[1].updateUrl.isEmpty());
        QVERIFY(info->plugins[1].extra.isEmpty());
        QVERIFY(info->otherPlugins.isEmpty());
        QVERIFY(info->extra.isEmpty());
        QCOMPARE(info->toJson(), json);

        const QJsonObject written = info->plugins[1].toJson();
        QVERIFY(!written.contains(QStringLiteral("updateUrl")));
    }

    // An entry that breaks a rule or repeats an id is skipped and written
    // back unchanged, after the usable ones.
    void workspaceSkipsBadPlugins()
    {
        const QString longName(81, QLatin1Char('n'));
        const QString longVersion(65, QLatin1Char('1'));
        const QString longId = QStringLiteral("a") + QString(64, QLatin1Char('b'));
        QJsonArray bad{
            7,
            QJsonValue(),
            QStringLiteral("notes"),
            QJsonObject{{"name", "No id"}, {"version", "1.0.0"}},
            QJsonObject{{"id", "Upper"}, {"name", "Upper"}, {"version", "1.0.0"}},
            QJsonObject{{"id", "-dash"}, {"name", "Dash"}, {"version", "1.0.0"}},
            QJsonObject{{"id", "has_underscore"}, {"name", "U"}, {"version", "1.0.0"}},
            QJsonObject{{"id", longId}, {"name", "Long id"}, {"version", "1.0.0"}},
            QJsonObject{{"id", 5}, {"name", "Number"}, {"version", "1.0.0"}},
            QJsonObject{{"id", "no-name"}, {"version", "1.0.0"}},
            QJsonObject{{"id", "blank-name"}, {"name", "   "}, {"version", "1.0.0"}},
            QJsonObject{{"id", "long-name"}, {"name", longName}, {"version", "1.0.0"}},
            QJsonObject{{"id", "no-version"}, {"name", "No version"}},
            QJsonObject{{"id", "empty-version"}, {"name", "E"}, {"version", ""}},
            QJsonObject{{"id", "long-version"}, {"name", "L"}, {"version", longVersion}},
            QJsonObject{{"id", "number-version"}, {"name", "N"}, {"version", 1}},
            QJsonObject{{"id", "bad-url"}, {"name", "U"}, {"version", "1.0.0"}, {"updateUrl", 3}},
        };
        const QJsonObject good{{"id", "a"}, {"name", "First"}, {"version", "1.0.0"}};
        const QJsonObject repeat{{"id", "a"}, {"name", "Second"}, {"version", "2.0.0"}};
        // At the limits of each rule, still usable.
        const QJsonObject edge{{"id", QStringLiteral("z") + QString(63, QLatin1Char('-'))},
                               {"name", QStringLiteral(" ") + QString(80, QLatin1Char('n')) + QStringLiteral(" ")},
                               {"version", QString(64, QLatin1Char('9'))}};

        QJsonArray stored{bad.at(0), good};
        for (qsizetype i = 1; i < bad.size(); ++i)
            stored.append(bad.at(i));
        stored.append(repeat);
        stored.append(edge);
        QJsonObject json{{"id", "w-1"}, {"plugins", stored}};

        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QCOMPARE(info->plugins.size(), std::size_t(2));
        QCOMPARE(info->plugins[0].name, QStringLiteral("First"));
        QCOMPARE(info->plugins[1].toJson(), edge);
        QJsonArray expectedOther = bad;
        expectedOther.append(repeat);
        QCOMPARE(info->otherPlugins, expectedOther);
        QVERIFY(!info->extra.contains(QStringLiteral("plugins")));

        QJsonArray expectedWritten{good, edge};
        for (const QJsonValue &other : expectedOther)
            expectedWritten.append(other);
        QCOMPARE(info->toJson().value(QStringLiteral("plugins")).toArray(), expectedWritten);

        // Reading what was written gives the same workspace.
        const auto again = WorkspaceInfo::fromJson(info->toJson());
        QVERIFY(again);
        QVERIFY(*again == *info);

        // Equality includes the skipped entries.
        WorkspaceInfo changed = *info;
        changed.otherPlugins.removeLast();
        QVERIFY(changed != *info);
    }

    // At most 64 entries are used; the rest are kept as others.
    void workspaceKeeps64Plugins()
    {
        QJsonArray stored;
        for (int i = 0; i < 66; ++i)
            stored.append(QJsonObject{{"id", QStringLiteral("p%1").arg(i)}, {"name", "P"}, {"version", "1.0.0"}});
        const auto info = WorkspaceInfo::fromJson(QJsonObject{{"id", "w-1"}, {"plugins", stored}});
        QVERIFY(info);
        QCOMPARE(info->plugins.size(), std::size_t(64));
        QCOMPARE(info->plugins.back().id, QStringLiteral("p63"));
        QCOMPARE(info->otherPlugins, (QJsonArray{stored.at(64), stored.at(65)}));
        QCOMPARE(info->toJson().value(QStringLiteral("plugins")).toArray(), stored);
    }

    // No list is written when there are no entries, usable or not.
    void workspaceEmptyPluginsNotWritten()
    {
        const auto empty = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1", "plugins": [] })"));
        QVERIFY(empty);
        QVERIFY(empty->plugins.empty());
        QVERIFY(!empty->toJson().contains(QStringLiteral("plugins")));

        const auto none = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1" })"));
        QVERIFY(none);
        QVERIFY(!none->toJson().contains(QStringLiteral("plugins")));

        // Only skipped entries: still written.
        const auto onlyBad = WorkspaceInfo::fromJson(parse(R"({ "id": "w-1", "plugins": [ 1 ] })"));
        QVERIFY(onlyBad);
        QVERIFY(onlyBad->plugins.empty());
        QCOMPARE(onlyBad->toJson().value(QStringLiteral("plugins")).toArray(), QJsonArray{1});
    }

    // A plugins value that is not an array is kept as it is.
    void workspaceNonArrayPluginsKept()
    {
        const QJsonObject json = parse(R"({ "id": "w-1", "name": "", "profiles": [], "defaultProfile": "",
            "plugins": { "id": "notes-board" } })");
        const auto info = WorkspaceInfo::fromJson(json);
        QVERIFY(info);
        QVERIFY(info->plugins.empty());
        QVERIFY(info->otherPlugins.isEmpty());
        QCOMPARE(info->extra.value(QStringLiteral("plugins")), json.value(QStringLiteral("plugins")));
        QCOMPARE(info->toJson(), json);
    }

    // Group

    void groupDefaults()
    {
        const auto group = Group::fromJson(parse(R"({ "id": "g-1" })"));
        QVERIFY(group);
        QCOMPARE(group->order, 0);
        QVERIFY(group->colour.isEmpty());
        QVERIFY(group->profile.isEmpty());
        // colour and profile are omitted when empty.
        QCOMPARE(group->toJson(), parse(R"({ "id": "g-1", "name": "", "order": 0 })"));
    }

    void groupFields()
    {
        QJsonObject json = parse(R"({ "id": "g-1", "name": "Work", "order": 2, "profile": "work" })");
        json.insert(QStringLiteral("colour"), QStringLiteral("#3B82F6"));
        const auto group = Group::fromJson(json);
        QVERIFY(group);
        QCOMPARE(group->name, QStringLiteral("Work"));
        QCOMPARE(group->order, 2);
        QCOMPARE(group->profile, QStringLiteral("work"));
        // The colour is read and written as stored, with the case it has.
        QCOMPARE(group->colour, QStringLiteral("#3B82F6"));
        QVERIFY(group->extra.isEmpty());
        QCOMPARE(group->toJson(), json);
    }

    // Project

    void projectDefaults()
    {
        const auto project = Project::fromJson(parse(R"({ "id": "p-1", "groupId": "g-1" })"));
        QVERIFY(project);
        QVERIFY(!project->isTrashed());
        QCOMPARE(project->toJson(), parse(R"({ "id": "p-1", "groupId": "g-1", "name": "", "order": 0 })"));
    }

    void projectFields()
    {
        const auto project = Project::fromJson(parse(R"({ "id": "p-1", "groupId": "g-1",
            "name": "Backend", "order": 3 })"));
        QVERIFY(project);
        QCOMPARE(project->groupId, QStringLiteral("g-1"));
        QCOMPARE(project->name, QStringLiteral("Backend"));
        QCOMPARE(project->order, 3);
        QVERIFY(project->extra.isEmpty());
    }

    // trashedAt is written only when set, read back as a field, and kept as
    // the string read.
    void trashedAt()
    {
        const auto project = Project::fromJson(parse(R"({ "id": "p-1", "groupId": "g-1",
            "trashedAt": "2026-10-29T10:00:00.500+00:00" })"));
        QVERIFY(project);
        QCOMPARE(project->trashedAt, QStringLiteral("2026-10-29T10:00:00.500+00:00"));
        QVERIFY(project->isTrashed());
        QVERIFY(project->extra.isEmpty());
        QCOMPARE(project->toJson().value(QStringLiteral("trashedAt")).toString(), project->trashedAt);
        Project restored = *project;
        restored.trashedAt.clear();
        QVERIFY(!restored.toJson().contains(QStringLiteral("trashedAt")));

        const auto task = Task::fromJson(parse(R"({ "id": "t-1", "projectId": "p-1",
            "trashedAt": "2026-10-29T11:00:00Z" })"));
        QVERIFY(task);
        QCOMPARE(task->trashedAt, QStringLiteral("2026-10-29T11:00:00Z"));
        QVERIFY(task->isTrashed());
        QVERIFY(task->extra.isEmpty());
        QCOMPARE(task->toJson().value(QStringLiteral("trashedAt")).toString(), task->trashedAt);
        Task restoredTask = *task;
        restoredTask.trashedAt.clear();
        QVERIFY(!restoredTask.toJson().contains(QStringLiteral("trashedAt")));
    }

    // Item

    void itemDefaults()
    {
        const auto item = Item::fromJson(parse(R"({ "id": "i-1", "kind": "web" })"));
        QVERIFY(item);
        QVERIFY(item->title.isEmpty());
        QVERIFY(!item->titleFromPage);
        QVERIFY(item->config.isEmpty());
        QVERIFY(item->profile.isEmpty());
        QVERIFY(item->addedAt.isEmpty());
        QVERIFY(item->source.isEmpty());
        QVERIFY(!item->favorite);
        QVERIFY(item->changedAt.isEmpty());
        // titleFromPage, profile, source, favorite and changedAt are omitted when not set.
        QCOMPARE(item->toJson(), parse(
            R"({ "id": "i-1", "kind": "web", "title": "", "config": {}, "addedAt": "" })"));
    }

    void itemFields()
    {
        const QJsonObject json = parse(R"({ "id": "i-1", "kind": "web", "title": "Docs",
            "titleFromPage": true, "config": { "url": "https:\/\/example.com\/" },
            "profile": "work", "addedAt": "2026-12-01T10:00:00Z", "source": "extension" })");
        const auto item = Item::fromJson(json);
        QVERIFY(item);
        QCOMPARE(item->kind, QStringLiteral("web"));
        QCOMPARE(item->title, QStringLiteral("Docs"));
        QVERIFY(item->titleFromPage);
        QCOMPARE(item->config.value(QStringLiteral("url")).toString(), QStringLiteral("https://example.com/"));
        QCOMPARE(item->profile, QStringLiteral("work"));
        QCOMPARE(item->addedAt, QStringLiteral("2026-12-01T10:00:00Z"));
        QCOMPARE(item->source, QStringLiteral("extension"));
        QVERIFY(item->extra.isEmpty());
        QCOMPARE(item->toJson(), json);
    }

    // titleFromPage, profile and source are written only when set, so other
    // items keep their files unchanged.
    void itemOptionalFields_data()
    {
        QTest::addColumn<QString>("key");
        QTest::newRow("titleFromPage") << QStringLiteral("titleFromPage");
        QTest::newRow("profile") << QStringLiteral("profile");
        QTest::newRow("source") << QStringLiteral("source");
        QTest::newRow("icon") << QStringLiteral("icon");
        QTest::newRow("favorite") << QStringLiteral("favorite");
        QTest::newRow("changedAt") << QStringLiteral("changedAt");
        QTest::newRow("titlePrefix") << QStringLiteral("titlePrefix");
        QTest::newRow("shortcut") << QStringLiteral("shortcut");
    }

    void itemOptionalFields()
    {
        QFETCH(QString, key);
        const auto item = Item::fromJson(parse(R"({ "id": "i-1", "kind": "web",
            "titleFromPage": true, "profile": "work", "source": "extension", "icon": "logo:jira",
            "favorite": true, "changedAt": "2026-12-11T10:00:00Z", "titlePrefix": "REVIEW",
            "shortcut": "Ctrl+Alt+J" })"));
        QVERIFY(item);
        QCOMPARE(item->titlePrefix, QStringLiteral("REVIEW"));
        QCOMPARE(item->shortcut, QStringLiteral("Ctrl+Alt+J"));
        QVERIFY(item->extra.isEmpty());
        QCOMPARE(item->changedAt, QStringLiteral("2026-12-11T10:00:00Z"));
        QCOMPARE(item->icon, QStringLiteral("logo:jira"));
        QVERIFY(item->favorite);
        QVERIFY(item->toJson().contains(key));
        Item cleared = *item;
        cleared.titleFromPage = false;
        cleared.profile.clear();
        cleared.source.clear();
        cleared.icon.clear();
        cleared.favorite = false;
        cleared.changedAt.clear();
        cleared.titlePrefix.clear();
        cleared.shortcut.clear();
        QVERIFY(!cleared.toJson().contains(key));

        // A titleFromPage of false that was stored is dropped on writing.
        const auto stored = Item::fromJson(parse(R"({ "id": "i-1", "kind": "web", "titleFromPage": false })"));
        QVERIFY(stored);
        QVERIFY(!stored->toJson().contains(QStringLiteral("titleFromPage")));
    }

    // The config of a kind this build does not know is kept as is.
    void itemConfigKept()
    {
        const QJsonObject json = parse(R"({ "id": "i-1", "kind": "future.chart", "title": "Chart",
            "config": { "series": [ { "x": 1, "y": [2.5, null] } ], "options": { "dark": true }, "n": 7 },
            "addedAt": "2026-12-01T10:00:00Z" })");
        const auto item = Item::fromJson(json);
        QVERIFY(item);
        QCOMPARE(item->kind, QStringLiteral("future.chart"));
        QCOMPARE(item->config, json.value(QStringLiteral("config")).toObject());
        QVERIFY(item->extra.isEmpty());
        QCOMPARE(item->toJson(), json);
    }

    // TabGroup

    void tabGroupDefaults()
    {
        const auto tabGroup = TabGroup::fromJson(parse(R"({ "id": "tg-1" })"));
        QVERIFY(tabGroup);
        QVERIFY(tabGroup->name.isEmpty());
        QCOMPARE(tabGroup->colour, QStringLiteral("grey"));
        QVERIFY(tabGroup->profile.isEmpty());
        QVERIFY(tabGroup->items.empty());
        QCOMPARE(tabGroup->toJson(), parse(R"({ "id": "tg-1", "name": "", "colour": "grey", "items": [] })"));
    }

    void tabGroupFields()
    {
        const QJsonObject json = parse(R"({ "id": "tg-1", "name": "Review", "colour": "cyan",
            "profile": "work", "items": [ { "id": "i-1", "kind": "web", "title": "A", "config": {},
            "addedAt": "" }, { "id": "i-2", "kind": "markdown", "title": "B", "config": {}, "addedAt": "" } ] })");
        const auto tabGroup = TabGroup::fromJson(json);
        QVERIFY(tabGroup);
        QCOMPARE(tabGroup->name, QStringLiteral("Review"));
        QCOMPARE(tabGroup->colour, QStringLiteral("cyan"));
        QCOMPARE(tabGroup->profile, QStringLiteral("work"));
        QCOMPARE(tabGroup->items.size(), std::size_t(2));
        QCOMPARE(tabGroup->items[0].id, QStringLiteral("i-1"));
        QCOMPARE(tabGroup->items[1].kind, QStringLiteral("markdown"));
        QVERIFY(tabGroup->extra.isEmpty());
        QCOMPARE(tabGroup->toJson(), json);

        TabGroup cleared = *tabGroup;
        cleared.profile.clear();
        QVERIFY(!cleared.toJson().contains(QStringLiteral("profile")));
    }

    // A colour name this build does not know, such as one from a newer
    // Chrome, is kept as it is.
    void tabGroupUnknownColourKept()
    {
        const auto tabGroup = TabGroup::fromJson(parse(R"({ "id": "tg-1", "colour": "magenta" })"));
        QVERIFY(tabGroup);
        QCOMPARE(tabGroup->colour, QStringLiteral("magenta"));
        QVERIFY(tabGroup->extra.isEmpty());
        QCOMPARE(tabGroup->toJson().value(QStringLiteral("colour")).toString(), QStringLiteral("magenta"));
    }

    // Focus tab group

    void focusGroupDefaults()
    {
        const auto group = FocusGroup::fromJson(parse(R"({ "id": "fg-1" })"));
        QVERIFY(group);
        QVERIFY(group->name.isEmpty());
        QCOMPARE(group->colour, QStringLiteral("grey"));
        QCOMPARE(group->order, 0);
        QVERIFY(group->items.isEmpty());
        QVERIFY(group->extra.isEmpty());
        QCOMPARE(group->toJson(),
                 parse(R"({ "id": "fg-1", "name": "", "colour": "grey", "order": 0, "items": [] })"));
    }

    void focusGroupFields()
    {
        const QJsonObject json = parse(R"({ "id": "fg-1", "name": "Release week", "colour": "cyan",
            "order": 3, "items": [ "i-2", "i-1" ] })");
        const auto group = FocusGroup::fromJson(json);
        QVERIFY(group);
        QCOMPARE(group->name, QStringLiteral("Release week"));
        QCOMPARE(group->colour, QStringLiteral("cyan"));
        QCOMPARE(group->order, 3);
        QCOMPARE(group->items, (QStringList{QStringLiteral("i-2"), QStringLiteral("i-1")}));
        QVERIFY(group->extra.isEmpty());
        QCOMPARE(group->toJson(), json);
    }

    void focusGroupUnknownFieldsKept()
    {
        const QJsonObject json = parse(R"({ "id": "fg-1", "name": "A", "colour": "blue", "order": 0,
            "items": [], "pinned": { "keep": [1] }, "order2": "x" })");
        const auto group = FocusGroup::fromJson(json);
        QVERIFY(group);
        QCOMPARE(group->extra.size(), 2);
        QCOMPARE(group->toJson(), json);
    }

    // The first of repeated ids stays, in its place.
    void focusGroupRepeatedIdsDropped()
    {
        const auto group = FocusGroup::fromJson(
            parse(R"({ "id": "fg-1", "items": [ "i-1", "i-2", "i-1", "i-3", "i-2" ] })"));
        QVERIFY(group);
        QCOMPARE(group->items, (QStringList{QStringLiteral("i-1"), QStringLiteral("i-2"), QStringLiteral("i-3")}));
        QVERIFY(group->extra.isEmpty());
        QCOMPARE(group->toJson().value(QStringLiteral("items")).toArray().size(), 3);
    }

    // An array with entries that are not strings is written back as stored.
    // Its strings are the references.
    void focusGroupItemsWithANumberKept()
    {
        const QJsonObject json = parse(R"({ "id": "fg-1", "name": "A", "colour": "grey", "order": 0,
            "items": [ "i-1", 7, "i-2", { "id": "i-9" }, "i-1" ] })");
        const auto group = FocusGroup::fromJson(json);
        QVERIFY(group);
        QCOMPARE(group->items, (QStringList{QStringLiteral("i-1"), QStringLiteral("i-2")}));
        QCOMPARE(group->extra.value(QStringLiteral("items")), json.value(QStringLiteral("items")));
        QCOMPARE(group->toJson(), json);

        // A value that is not an array falls back to no items, and stays.
        const auto notArray = FocusGroup::fromJson(parse(R"({ "id": "fg-1", "items": "i-1" })"));
        QVERIFY(notArray);
        QVERIFY(notArray->items.isEmpty());
        QCOMPARE(notArray->toJson().value(QStringLiteral("items")).toString(), QStringLiteral("i-1"));
    }

    // Task

    void taskDefaults()
    {
        const auto task = Task::fromJson(parse(R"({ "id": "t-1", "projectId": "p-1" })"));
        QVERIFY(task);
        QCOMPARE(task->state, TaskState::Active);
        QVERIFY(!task->isClosed());
        QVERIFY(!task->isTrashed());
        QCOMPARE(task->toJson(), parse(R"({ "id": "t-1", "projectId": "p-1", "title": "",
            "state": "active", "order": 0, "tabGroups": [] })"));
    }

    // A task's colour is written only when set, and kept as given.
    void taskColour()
    {
        const auto task = Task::fromJson(QJsonObject{{QStringLiteral("id"), QStringLiteral("t-1")},
                                                     {QStringLiteral("projectId"), QStringLiteral("p-1")},
                                                     {QStringLiteral("colour"), QStringLiteral("#14b8a6")}});
        QVERIFY(task);
        QCOMPARE(task->colour, QStringLiteral("#14b8a6"));
        QVERIFY(task->extra.isEmpty());
        QCOMPARE(task->toJson().value(QStringLiteral("colour")).toString(), QStringLiteral("#14b8a6"));
        Task cleared = *task;
        cleared.colour.clear();
        QVERIFY(!cleared.toJson().contains(QStringLiteral("colour")));
    }

    void taskFields()
    {
        const auto task = Task::fromJson(parse(FullTask));
        QVERIFY(task);
        QCOMPARE(task->title, QStringLiteral("Review MR 13500"));
        QCOMPARE(task->state, TaskState::Done);
        QVERIFY(task->isClosed());
        QCOMPARE(task->order, 4);
        QCOMPARE(task->tabGroups.size(), std::size_t(2));
        const TabGroup &review = task->tabGroups[0];
        QCOMPARE(review.colour, QStringLiteral("blue"));
        QCOMPARE(review.items.size(), std::size_t(2));
        QVERIFY(review.items[0].titleFromPage);
        QCOMPARE(review.items[1].profile, QStringLiteral("personal"));
        QCOMPARE(review.items[1].addedAt, QStringLiteral("2026-12-01T10:05:00.123Z"));
        QVERIFY(task->tabGroups[1].items.empty());
    }

    void taskStates_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<TaskState>("state");
        QTest::addColumn<bool>("closed");
        QTest::newRow("active") << QStringLiteral("active") << TaskState::Active << false;
        QTest::newRow("done") << QStringLiteral("done") << TaskState::Done << true;
        QTest::newRow("archived") << QStringLiteral("archived") << TaskState::Archived << true;
    }

    void taskStates()
    {
        QFETCH(QString, text);
        QFETCH(TaskState, state);
        QFETCH(bool, closed);
        QCOMPARE(taskStateToString(state), text);
        QVERIFY(taskStateFromString(text) == state);

        QJsonObject json = parse(R"({ "id": "t-1", "projectId": "p-1" })");
        json.insert(QStringLiteral("state"), text);
        const auto task = Task::fromJson(json);
        QVERIFY(task);
        QCOMPARE(task->state, state);
        QCOMPARE(task->isClosed(), closed);
        QVERIFY(task->extra.isEmpty());
        QCOMPARE(task->toJson().value(QStringLiteral("state")).toString(), text);
    }

    void taskStateFromUnknownText()
    {
        QVERIFY(!taskStateFromString(QStringLiteral("paused")));
        QVERIFY(!taskStateFromString(QStringLiteral("Done")));
        QVERIFY(!taskStateFromString(QString()));
    }

    // InboxEntry

    void inboxEntryFields()
    {
        const QJsonObject json = parse(R"({ "id": "e-1", "suggestedName": "Research",
            "item": { "id": "i-1", "kind": "web", "title": "Page", "config": { "url": "https:\/\/a.example" },
                      "addedAt": "2026-12-01T10:00:00Z", "source": "extension" } })");
        const auto entry = InboxEntry::fromJson(json);
        QVERIFY(entry);
        QCOMPARE(entry->id, QStringLiteral("e-1"));
        QCOMPARE(entry->suggestedName, QStringLiteral("Research"));
        QCOMPARE(entry->item.id, QStringLiteral("i-1"));
        QCOMPARE(entry->item.source, QStringLiteral("extension"));
        QVERIFY(entry->extra.isEmpty());
        QCOMPARE(entry->toJson(), json);
    }

    // suggestedName is written only when set.
    void inboxEntryWithoutSuggestedName()
    {
        const auto entry = InboxEntry::fromJson(parse(R"({ "id": "e-1",
            "item": { "id": "i-1", "kind": "web" } })"));
        QVERIFY(entry);
        QVERIFY(entry->suggestedName.isEmpty());
        QCOMPARE(entry->toJson(), parse(R"({ "id": "e-1",
            "item": { "id": "i-1", "kind": "web", "title": "", "config": {}, "addedAt": "" } })"));
    }

    // Unknown fields

    void unknownFieldsKept()
    {
        const auto task = Task::fromJson(parse(FullTask));
        QVERIFY(task);
        QCOMPARE(task->extra, parse(R"({ "priority": 1, "unknownTop": { "keep": "me" } })"));
        QCOMPARE(task->tabGroups[0].extra, parse(R"({ "collapsed": true })"));
        QCOMPARE(task->tabGroups[0].items[0].extra, parse(R"({ "futureField": { "keep": [true] } })"));

        const QJsonObject json = task->toJson();
        QCOMPARE(json.value(QStringLiteral("unknownTop")).toObject(), parse(R"({ "keep": "me" })"));
        const QJsonObject tabGroup = json.value(QStringLiteral("tabGroups")).toArray().at(0).toObject();
        QVERIFY(tabGroup.value(QStringLiteral("collapsed")).toBool());
        const QJsonObject item = tabGroup.value(QStringLiteral("items")).toArray().at(0).toObject();
        QCOMPARE(item.value(QStringLiteral("futureField")).toObject(), parse(R"({ "keep": [true] })"));

        const auto entry = InboxEntry::fromJson(parse(R"({ "id": "e-1", "pinned": [1],
            "item": { "id": "i-1", "kind": "web", "zoom": 1.25 } })"));
        QVERIFY(entry);
        QCOMPARE(entry->extra, parse(R"({ "pinned": [1] })"));
        QCOMPARE(entry->item.extra, parse(R"({ "zoom": 1.25 })"));
        QCOMPARE(entry->toJson().value(QStringLiteral("item")).toObject().value(QStringLiteral("zoom")).toDouble(), 1.25);
    }

    // Mirante Pages has no priority (decision 0020). One from another app is
    // kept like any unknown field.
    void priorityKeptAsUnknown_data()
    {
        QTest::addColumn<QString>("entity");
        QTest::newRow("project") << "Project";
        QTest::newRow("task") << "Task";
    }

    void priorityKeptAsUnknown()
    {
        QFETCH(QString, entity);
        const QJsonObject json = parse(R"({ "id": "x-1", "groupId": "g-1", "projectId": "p-1", "priority": 0 })");
        QJsonObject extra;
        QJsonObject written;
        if (entity == QLatin1String("Project")) {
            const auto project = Project::fromJson(json);
            QVERIFY(project);
            extra = project->extra;
            written = project->toJson();
        } else {
            const auto task = Task::fromJson(json);
            QVERIFY(task);
            extra = task->extra;
            written = task->toJson();
        }
        QCOMPARE(extra.value(QStringLiteral("priority")).toInt(-1), 0);
        QCOMPARE(written.value(QStringLiteral("priority")).toInt(-1), 0);
    }

    // Wrong types

    void wrongTypesKept_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<QString>("key");

        // Each row is a Task with one wrong field.
        QTest::newRow("title") << QByteArray(R"({ "title": 5 })") << QStringLiteral("title");
        QTest::newRow("state unknown") << QByteArray(R"({ "state": "paused" })") << QStringLiteral("state");
        QTest::newRow("state number") << QByteArray(R"({ "state": 1 })") << QStringLiteral("state");
        QTest::newRow("order text") << QByteArray(R"({ "order": "1" })") << QStringLiteral("order");
        QTest::newRow("order fraction") << QByteArray(R"({ "order": 2.5 })") << QStringLiteral("order");
        QTest::newRow("order huge") << QByteArray(R"({ "order": 1e20 })") << QStringLiteral("order");
        QTest::newRow("order too low") << QByteArray(R"({ "order": -3000000000 })") << QStringLiteral("order");
        QTest::newRow("tabGroups object") << QByteArray(R"({ "tabGroups": { "a": 1 } })") << QStringLiteral("tabGroups");
        QTest::newRow("tabGroups null") << QByteArray(R"({ "tabGroups": null })") << QStringLiteral("tabGroups");
        QTest::newRow("trashedAt") << QByteArray(R"({ "trashedAt": 0 })") << QStringLiteral("trashedAt");
    }

    void wrongTypesKept()
    {
        QFETCH(QByteArray, text);
        QFETCH(QString, key);

        QJsonObject json = parse(text.constData());
        json.insert(QStringLiteral("id"), QStringLiteral("t-1"));
        json.insert(QStringLiteral("projectId"), QStringLiteral("p-1"));
        const auto task = Task::fromJson(json);
        QVERIFY(task);
        // The default is used.
        const Task defaults;
        QCOMPARE(task->title, defaults.title);
        QCOMPARE(task->state, defaults.state);
        QCOMPARE(task->order, defaults.order);
        QVERIFY(task->tabGroups.empty());
        QCOMPARE(task->trashedAt, defaults.trashedAt);
        // The original value is kept and written back.
        QCOMPARE(task->extra.size(), 1);
        QCOMPARE(task->extra.value(key), json.value(key));
        QCOMPARE(task->toJson().value(key), json.value(key));
    }

    void wrongTypesInOtherEntities()
    {
        const QJsonObject groupJson = parse(R"({ "id": "g-1", "name": null, "order": "1",
            "colour": 5, "profile": 7 })");
        const auto group = Group::fromJson(groupJson);
        QVERIFY(group);
        QVERIFY(group->name.isEmpty());
        QCOMPARE(group->order, 0);
        QVERIFY(group->colour.isEmpty());
        QVERIFY(group->profile.isEmpty());
        QCOMPARE(group->extra.size(), 4);
        QCOMPARE(group->toJson(), groupJson);

        const QJsonObject projectJson = parse(R"({ "id": "p-1", "groupId": "g-1", "name": [],
            "order": true, "trashedAt": {} })");
        const auto project = Project::fromJson(projectJson);
        QVERIFY(project);
        QVERIFY(project->name.isEmpty());
        QCOMPARE(project->order, 0);
        QVERIFY(!project->isTrashed());
        QCOMPARE(project->extra.size(), 3);
        QCOMPARE(project->toJson(), projectJson);

        const QJsonObject itemJson = parse(R"({ "id": "i-1", "kind": "web", "title": 1,
            "titleFromPage": "yes", "config": "url=x", "profile": false, "addedAt": 1700000000,
            "source": ["extension"] })");
        const auto item = Item::fromJson(itemJson);
        QVERIFY(item);
        QVERIFY(item->title.isEmpty());
        QVERIFY(!item->titleFromPage);
        QVERIFY(item->config.isEmpty());
        QVERIFY(item->profile.isEmpty());
        QVERIFY(item->addedAt.isEmpty());
        QVERIFY(item->source.isEmpty());
        QCOMPARE(item->extra.size(), 6);
        QCOMPARE(item->toJson(), itemJson);

        const QJsonObject tabGroupJson = parse(R"({ "id": "tg-1", "name": 2, "colour": 3,
            "profile": {}, "items": "none" })");
        const auto tabGroup = TabGroup::fromJson(tabGroupJson);
        QVERIFY(tabGroup);
        QVERIFY(tabGroup->name.isEmpty());
        QCOMPARE(tabGroup->colour, QStringLiteral("grey"));
        QVERIFY(tabGroup->profile.isEmpty());
        QVERIFY(tabGroup->items.empty());
        QCOMPARE(tabGroup->extra.size(), 4);
        QCOMPARE(tabGroup->toJson(), tabGroupJson);

        const QJsonObject entryJson = parse(R"({ "id": "e-1", "item": { "id": "i-1", "kind": "web",
            "title": "", "config": {}, "addedAt": "" }, "suggestedName": 9 })");
        const auto entry = InboxEntry::fromJson(entryJson);
        QVERIFY(entry);
        QVERIFY(entry->suggestedName.isEmpty());
        QCOMPARE(entry->toJson(), entryJson);

        const QJsonObject profileJson = parse(R"({ "id": "work", "name": 4 })");
        const auto profile = Profile::fromJson(profileJson);
        QVERIFY(profile);
        QVERIFY(profile->name.isEmpty());
        QCOMPARE(profile->toJson(), profileJson);

        const QJsonObject workspaceJson = parse(R"({ "id": "w-1", "name": true,
            "profiles": { "id": "default" }, "defaultProfile": 1 })");
        const auto info = WorkspaceInfo::fromJson(workspaceJson);
        QVERIFY(info);
        QVERIFY(info->name.isEmpty());
        QVERIFY(info->profiles.empty());
        QVERIFY(info->defaultProfile.isEmpty());
        QCOMPARE(info->extra.size(), 3);
        QCOMPARE(info->toJson(), workspaceJson);
    }

    // Unusable data

    void badData_data()
    {
        QTest::addColumn<QString>("entity");
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<QString>("errorPart");

        QTest::newRow("profile no id") << "Profile" << QByteArray(R"({ "name": "a" })") << "\"id\"";
        QTest::newRow("workspace no id") << "WorkspaceInfo" << QByteArray(R"({ "name": "a" })") << "\"id\"";
        QTest::newRow("group no id") << "Group" << QByteArray(R"({})") << "\"id\"";
        QTest::newRow("group id number") << "Group" << QByteArray(R"({ "id": 5 })") << "\"id\"";
        QTest::newRow("group id empty") << "Group" << QByteArray(R"({ "id": "" })") << "\"id\"";
        QTest::newRow("project no id") << "Project" << QByteArray(R"({ "groupId": "g" })") << "\"id\"";
        QTest::newRow("project no groupId") << "Project" << QByteArray(R"({ "id": "p" })") << "\"groupId\"";
        QTest::newRow("item no id") << "Item" << QByteArray(R"({ "kind": "web" })") << "\"id\"";
        QTest::newRow("item no kind") << "Item" << QByteArray(R"({ "id": "i" })") << "\"kind\"";
        QTest::newRow("item kind number") << "Item" << QByteArray(R"({ "id": "i", "kind": 3 })") << "\"kind\"";
        QTest::newRow("item kind empty") << "Item" << QByteArray(R"({ "id": "i", "kind": "" })") << "\"kind\"";
        QTest::newRow("tab group no id") << "TabGroup" << QByteArray(R"({ "name": "a" })") << "\"id\"";
        QTest::newRow("tab group bad item") << "TabGroup"
            << QByteArray(R"({ "id": "tg", "items": [ { "id": "i" } ] })")
            << "items[0]: missing or invalid \"kind\"";
        QTest::newRow("tab group item not object") << "TabGroup"
            << QByteArray(R"({ "id": "tg", "items": [ "https:\/\/a.example" ] })")
            << "items[0]: not an object";
        QTest::newRow("task no id") << "Task" << QByteArray(R"({ "projectId": "p" })") << "\"id\"";
        QTest::newRow("task no projectId") << "Task" << QByteArray(R"({ "id": "t" })") << "\"projectId\"";
        QTest::newRow("task bad tab group") << "Task"
            << QByteArray(R"({ "id": "t", "projectId": "p", "tabGroups": [ { "name": "a" } ] })")
            << "tabGroups[0]: missing or invalid \"id\"";
        QTest::newRow("task tab group not object") << "Task"
            << QByteArray(R"({ "id": "t", "projectId": "p", "tabGroups": [ 1 ] })")
            << "tabGroups[0]: not an object";
        QTest::newRow("task bad nested item") << "Task"
            << QByteArray(R"({ "id": "t", "projectId": "p", "tabGroups": [ { "id": "a" },
                { "id": "b", "items": [ { "id": "i-1", "kind": "web" }, { "kind": "web" } ] } ] })")
            << "tabGroups[1]: items[1]: missing or invalid \"id\"";
        QTest::newRow("inbox entry no id") << "InboxEntry"
            << QByteArray(R"({ "item": { "id": "i", "kind": "web" } })") << "\"id\"";
        QTest::newRow("inbox entry no item") << "InboxEntry" << QByteArray(R"({ "id": "e" })") << "\"item\"";
        QTest::newRow("inbox entry item not object") << "InboxEntry"
            << QByteArray(R"({ "id": "e", "item": "https:\/\/a.example" })") << "\"item\"";
        QTest::newRow("inbox entry bad item") << "InboxEntry"
            << QByteArray(R"({ "id": "e", "item": { "id": "i" } })") << "item: missing or invalid \"kind\"";
        QTest::newRow("focus group no id") << "FocusGroup" << QByteArray(R"({ "items": [ "i" ] })") << "\"id\"";
        QTest::newRow("focus group id empty") << "FocusGroup" << QByteArray(R"({ "id": "" })") << "\"id\"";
    }

    void badData()
    {
        QFETCH(QString, entity);
        QFETCH(QByteArray, text);
        QFETCH(QString, errorPart);

        const QJsonObject json = parse(text.constData());
        QString error;
        bool failed = false;
        if (entity == QLatin1String("Profile"))
            failed = fails<Profile>(json, &error);
        else if (entity == QLatin1String("WorkspaceInfo"))
            failed = fails<WorkspaceInfo>(json, &error);
        else if (entity == QLatin1String("Group"))
            failed = fails<Group>(json, &error);
        else if (entity == QLatin1String("Project"))
            failed = fails<Project>(json, &error);
        else if (entity == QLatin1String("Item"))
            failed = fails<Item>(json, &error);
        else if (entity == QLatin1String("TabGroup"))
            failed = fails<TabGroup>(json, &error);
        else if (entity == QLatin1String("Task"))
            failed = fails<Task>(json, &error);
        else if (entity == QLatin1String("InboxEntry"))
            failed = fails<InboxEntry>(json, &error);
        else if (entity == QLatin1String("FocusGroup"))
            failed = fails<FocusGroup>(json, &error);
        else
            QFAIL("unknown entity");
        QVERIFY(failed);
        QVERIFY2(error.contains(errorPart), qPrintable(error));
    }

    // Equality

    void equality()
    {
        const auto a = Task::fromJson(parse(FullTask));
        const auto b = Task::fromJson(parse(FullTask));
        QVERIFY(a && b);
        QVERIFY(*a == *b);
        QVERIFY(!(*a != *b));
        Task changed = *b;
        changed.tabGroups[0].items[1].extra.insert(QStringLiteral("x"), 1);
        QVERIFY(*a != changed);

        Item item;
        item.id = QStringLiteral("i-1");
        item.kind = QStringLiteral("web");
        Item other = item;
        QVERIFY(item == other);
        other.titleFromPage = true;
        QVERIFY(item != other);

        InboxEntry entry;
        entry.id = QStringLiteral("e-1");
        entry.item = item;
        InboxEntry otherEntry = entry;
        QVERIFY(entry == otherEntry);
        otherEntry.suggestedName = QStringLiteral("Research");
        QVERIFY(entry != otherEntry);

        FocusGroup focus;
        focus.id = QStringLiteral("fg-1");
        focus.items = {QStringLiteral("i-1")};
        FocusGroup otherFocus = focus;
        QVERIFY(focus == otherFocus);
        otherFocus.items.append(QStringLiteral("i-2"));
        QVERIFY(focus != otherFocus);
    }

    // Round trips

    void roundTrips_data()
    {
        QTest::addColumn<QString>("entity");
        QTest::addColumn<QByteArray>("text");

        QTest::newRow("task") << "Task" << QByteArray(FullTask);
        QTest::newRow("workspace") << "WorkspaceInfo" << QByteArray(R"({ "id": "w-1", "name": "Sample",
            "profiles": [ { "id": "default", "name": "Default" }, { "id": "work", "name": "Work", "x": [1] } ],
            "defaultProfile": "default", "schemaVersion": 1, "theme": { "dark": true } })");
        QTest::newRow("group") << "Group" << QByteArray(R"({ "id": "g-1", "name": "Work", "order": 1,
            "profile": "work", "profileOverrides": { "gitlab.com": "shared" }, "schemaVersion": 1 })");
        QTest::newRow("project") << "Project" << QByteArray(R"({ "id": "p-1", "groupId": "g-1",
            "name": "Backend", "order": 7, "priority": 3, "folders": [ { "id": "f-1" } ],
            "trashedAt": "2026-10-29T10:00:00Z", "archivedAt": null })");
        QTest::newRow("inbox entry") << "InboxEntry" << QByteArray(R"({ "id": "e-1",
            "item": { "id": "i-1", "kind": "web", "title": "Page", "titleFromPage": true,
                      "config": { "url": "https:\/\/a.example\/" }, "addedAt": "2026-12-01T10:00:00Z",
                      "source": "extension" },
            "suggestedName": "Research", "schemaVersion": 1 })");
        QTest::newRow("focus group") << "FocusGroup" << QByteArray(R"({ "id": "fg-1", "name": "Release",
            "colour": "purple", "order": 2, "items": [ "i-1", "i-2" ], "schemaVersion": 1, "x": [true] })");
        QTest::newRow("focus group, odd items") << "FocusGroup" << QByteArray(R"({ "id": "fg-1", "name": 4,
            "colour": null, "order": 1.5, "items": [ "i-1", null, "i-1" ] })");
        QTest::newRow("wrong types") << "Task" << QByteArray(R"({ "id": "t-1", "projectId": "p-1",
            "title": 1, "state": "later", "priority": 9, "order": "x", "tabGroups": {},
            "trashedAt": false })");
    }

    void roundTrips()
    {
        QFETCH(QString, entity);
        QFETCH(QByteArray, text);

        const QJsonObject json = parse(text.constData());
        QJsonObject result;
        if (entity == QLatin1String("Task"))
            result = roundTrip<Task>(json);
        else if (entity == QLatin1String("WorkspaceInfo"))
            result = roundTrip<WorkspaceInfo>(json);
        else if (entity == QLatin1String("Group"))
            result = roundTrip<Group>(json);
        else if (entity == QLatin1String("Project"))
            result = roundTrip<Project>(json);
        else if (entity == QLatin1String("InboxEntry"))
            result = roundTrip<InboxEntry>(json);
        else if (entity == QLatin1String("FocusGroup"))
            result = roundTrip<FocusGroup>(json);
        else
            QFAIL("unknown entity");
        QCOMPARE(result, json);
        // Writing is stable.
        QCOMPARE(QJsonDocument(result).toJson(), QJsonDocument(json).toJson());
    }
};

QTEST_GUILESS_MAIN(TestEntities)
#include "tst_entities.moc"
