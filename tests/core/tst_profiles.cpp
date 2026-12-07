// Tests the profile choice of core/Profiles: each level of the choice,
// profiles the workspace does not list, the default when it is not listed,
// and Inbox items. See docs/data-model.md#profile.
#include "core/Model.h"
#include "core/Profiles.h"

#include <QTest>

#include <utility>

using namespace mirantepages;

namespace {

Profile makeProfile(const QString &id, const QString &name)
{
    Profile profile;
    profile.id = id;
    profile.name = name;
    return profile;
}

Item makeItem(const QString &id, const QString &profile = QString())
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.profile = profile;
    return item;
}

// The workspace lists "home", "work" and "bank", with "work" as the default.
// g1 uses "bank"; g2 names "gone", which is not listed; g3 names none.
// t1 (in p1 of g1) holds tg1, which names "home", with i1 (no profile) and
// i2 ("work"), and tg2, which names none, with i3 (no profile) and i4
// ("gone"). t2 (in p2 of g2) holds tg3 with i5. t3 (in p3 of g3) holds tg4
// with i6. The Inbox holds e1 with item n1 ("home") and e2 with item n2
// ("gone").
ModelData sampleData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("w1");
    data.workspace.profiles = {makeProfile(QStringLiteral("home"), QStringLiteral("Home")),
                               makeProfile(QStringLiteral("work"), QStringLiteral("Work")),
                               makeProfile(QStringLiteral("bank"), QStringLiteral("Bank"))};
    data.workspace.defaultProfile = QStringLiteral("work");

    Group g1;
    g1.id = QStringLiteral("g1");
    g1.profile = QStringLiteral("bank");
    Group g2;
    g2.id = QStringLiteral("g2");
    g2.profile = QStringLiteral("gone");
    Group g3;
    g3.id = QStringLiteral("g3");
    data.groups = {g1, g2, g3};

    const auto project = [](const QString &id, const QString &groupId) {
        Project p;
        p.id = id;
        p.groupId = groupId;
        return p;
    };
    data.projects = {project(QStringLiteral("p1"), QStringLiteral("g1")),
                     project(QStringLiteral("p2"), QStringLiteral("g2")),
                     project(QStringLiteral("p3"), QStringLiteral("g3"))};

    const auto tabGroup = [](const QString &id, const QString &profile, std::vector<Item> items) {
        TabGroup tg;
        tg.id = id;
        tg.profile = profile;
        tg.items = std::move(items);
        return tg;
    };
    Task t1;
    t1.id = QStringLiteral("t1");
    t1.projectId = QStringLiteral("p1");
    t1.tabGroups = {tabGroup(QStringLiteral("tg1"), QStringLiteral("home"),
                             {makeItem(QStringLiteral("i1")), makeItem(QStringLiteral("i2"), QStringLiteral("work"))}),
                    tabGroup(QStringLiteral("tg2"), QString(),
                             {makeItem(QStringLiteral("i3")), makeItem(QStringLiteral("i4"), QStringLiteral("gone"))})};
    Task t2;
    t2.id = QStringLiteral("t2");
    t2.projectId = QStringLiteral("p2");
    t2.tabGroups = {tabGroup(QStringLiteral("tg3"), QString(), {makeItem(QStringLiteral("i5"))})};
    Task t3;
    t3.id = QStringLiteral("t3");
    t3.projectId = QStringLiteral("p3");
    t3.tabGroups = {tabGroup(QStringLiteral("tg4"), QString(), {makeItem(QStringLiteral("i6"))})};
    data.tasks = {t1, t2, t3};

    InboxEntry e1;
    e1.id = QStringLiteral("e1");
    e1.item = makeItem(QStringLiteral("n1"), QStringLiteral("home"));
    InboxEntry e2;
    e2.id = QStringLiteral("e2");
    e2.item = makeItem(QStringLiteral("n2"), QStringLiteral("gone"));
    data.inbox = {e1, e2};
    return data;
}

} // namespace

class TestProfiles : public QObject {
    Q_OBJECT

private slots:
    void findAndName()
    {
        Model model;
        model.reset(sampleData());
        const Profile *bank = profiles::find(model, QStringLiteral("bank"));
        QVERIFY(bank);
        QCOMPARE(bank->name, QStringLiteral("Bank"));
        QVERIFY(!profiles::find(model, QStringLiteral("gone")));
        QVERIFY(!profiles::find(model, QString()));
        QCOMPARE(profiles::name(model, QStringLiteral("home")), QStringLiteral("Home"));
        QCOMPARE(profiles::name(model, QStringLiteral("gone")), QStringLiteral("gone"));
    }

    void defaultWhenListed()
    {
        Model model;
        model.reset(sampleData());
        QCOMPARE(profiles::defaultProfile(model), QStringLiteral("work"));
    }

    void firstProfileWhenDefaultNotListed()
    {
        ModelData data = sampleData();
        data.workspace.defaultProfile = QStringLiteral("gone");
        Model model;
        model.reset(data);
        QCOMPARE(profiles::defaultProfile(model), QStringLiteral("home"));
        // Items that fall back on the default get the first profile too.
        QCOMPARE(profiles::ofItem(model, QStringLiteral("i5")), QStringLiteral("home"));

        data.workspace.defaultProfile.clear();
        model.reset(data);
        QCOMPARE(profiles::defaultProfile(model), QStringLiteral("home"));
    }

    // A workspace that lists no profiles has the model's "default" one.
    void workspaceWithoutProfiles()
    {
        ModelData data = sampleData();
        data.workspace.profiles.clear();
        Model model;
        model.reset(data);
        QCOMPARE(profiles::defaultProfile(model), QStringLiteral("default"));
        QCOMPARE(profiles::ofItem(model, QStringLiteral("i2")), QStringLiteral("default"));
        QCOMPARE(profiles::ofItem(model, QStringLiteral("n1")), QStringLiteral("default"));
    }

    void ofGroup()
    {
        Model model;
        model.reset(sampleData());
        QCOMPARE(profiles::ofGroup(model, QStringLiteral("g1")), QStringLiteral("bank"));
        // Not listed: the default.
        QCOMPARE(profiles::ofGroup(model, QStringLiteral("g2")), QStringLiteral("work"));
        QCOMPARE(profiles::ofGroup(model, QStringLiteral("g3")), QStringLiteral("work"));
        QCOMPARE(profiles::ofGroup(model, QStringLiteral("unknown")), QStringLiteral("work"));
    }

    void ofTabGroup()
    {
        Model model;
        model.reset(sampleData());
        QCOMPARE(profiles::ofTabGroup(model, QStringLiteral("tg1")), QStringLiteral("home"));
        QCOMPARE(profiles::ofTabGroup(model, QStringLiteral("tg2")), QStringLiteral("bank"));
        QCOMPARE(profiles::ofTabGroup(model, QStringLiteral("tg3")), QStringLiteral("work"));
        QCOMPARE(profiles::ofTabGroup(model, QStringLiteral("tg4")), QStringLiteral("work"));
        QCOMPARE(profiles::ofTabGroup(model, QStringLiteral("unknown")), QStringLiteral("work"));
    }

    // Each level of the choice: the item's own, its tab group's, its group's
    // and the default, skipping a profile the workspace does not list.
    void ofItem_data()
    {
        QTest::addColumn<QString>("item");
        QTest::addColumn<QString>("expected");
        QTest::newRow("item's own") << QStringLiteral("i2") << QStringLiteral("work");
        QTest::newRow("tab group's") << QStringLiteral("i1") << QStringLiteral("home");
        QTest::newRow("group's") << QStringLiteral("i3") << QStringLiteral("bank");
        QTest::newRow("item's not listed") << QStringLiteral("i4") << QStringLiteral("bank");
        QTest::newRow("group's not listed") << QStringLiteral("i5") << QStringLiteral("work");
        QTest::newRow("default") << QStringLiteral("i6") << QStringLiteral("work");
        QTest::newRow("unknown item") << QStringLiteral("unknown") << QStringLiteral("work");
    }

    void ofItem()
    {
        QFETCH(QString, item);
        QFETCH(QString, expected);
        Model model;
        model.reset(sampleData());
        QCOMPARE(profiles::ofItem(model, item), expected);
    }

    // An Inbox item uses its own profile when listed, else the default, and
    // never a group's.
    void inboxItems()
    {
        Model model;
        model.reset(sampleData());
        QCOMPARE(profiles::ofItem(model, QStringLiteral("n1")), QStringLiteral("home"));
        QCOMPARE(profiles::ofItem(model, QStringLiteral("n2")), QStringLiteral("work"));
    }
};

QTEST_GUILESS_MAIN(TestProfiles)
#include "tst_profiles.moc"
