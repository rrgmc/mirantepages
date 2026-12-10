// Tests NewItemMenu::fill(), the entries of the + menus: the built-in kinds'
// entries in the registry's order, a kind with several choices whose entries
// come and go as a plugin kind's do when plugins are turned on and off, the
// only list, disabled entries, and the choice an entry passes on.
#include "kinds/KindRegistry.h"
#include "ui/LineIcons.h"
#include "ui/NewItemMenu.h"

#include <QAction>
#include <QImage>
#include <QMenu>
#include <QPixmap>
#include <QTest>

#include <algorithm>
#include <memory>
#include <vector>

using namespace mirantepages;

namespace {

// A kind like the plugin kind: one choice per "running plugin", and none
// while off.
class FakePluginKind : public ItemKind {
public:
    bool on = true;
    QIcon icon;

    QString id() const override { return QStringLiteral("fake"); }
    QString name() const override { return QStringLiteral("Fake"); }
    QString iconName() const override { return QStringLiteral("plugin"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Fake"); }
    std::vector<NewItemChoice> newItemChoices() const override
    {
        if (!on)
            return {};
        return {
            NewItemChoice{id(), QStringLiteral("Notes board"), icon,
                          QJsonObject{{QStringLiteral("plugin"), QStringLiteral("notes-board")}},
                          QStringLiteral("Notes board")},
            NewItemChoice{id(), QStringLiteral("Hello"), QIcon(),
                          QJsonObject{{QStringLiteral("plugin"), QStringLiteral("hello")}}, QStringLiteral("Hello")},
        };
    }
};

// A kind whose one choice has an & in its name.
class RenamedKind : public FakePluginKind {
public:
    std::vector<NewItemChoice> newItemChoices() const override
    {
        return {NewItemChoice{id(), QStringLiteral("R&D board"), QIcon(), QJsonObject(), QStringLiteral("R&D board")}};
    }
};

QStringList texts(const QMenu &menu)
{
    QStringList result;
    for (const QAction *action : menu.actions())
        result << action->text();
    return result;
}

QImage image(const QIcon &icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage().convertToFormat(QImage::Format_ARGB32); }

} // namespace

class TestNewItemMenu : public QObject {
    Q_OBJECT

    KindRegistry kinds;
    FakePluginKind *fake = nullptr;

private slots:
    void initTestCase()
    {
        registerKinds(kinds);
        auto kind = std::make_unique<FakePluginKind>();
        QPixmap red(16, 16);
        red.fill(Qt::red);
        kind->icon = QIcon(red);
        fake = kind.get();
        kinds.add(std::move(kind));
    }

    void init() { fake->on = true; }

    // The plugin kind of registerKinds() without services offers nothing,
    // so the built-in entries come first, then the fake kind's two.
    void entriesInTheRegistrysOrder()
    {
        QMenu menu;
        NewItemMenu::fill(&menu, kinds, nullptr);
        QCOMPARE(texts(menu), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note"),
                                           QStringLiteral("Notes board"), QStringLiteral("Hello")}));
        const QList<QAction *> actions = menu.actions();
        QVERIFY(std::all_of(actions.begin(), actions.end(), [](QAction *action) { return action->isEnabled(); }));
        // A choice's own icon, else its kind's line icon.
        QCOMPARE(image(actions[0]->icon()), image(lineIcon(kinds.find(QStringLiteral("web"))->iconName())));
        QCOMPARE(image(actions[2]->icon()), image(fake->icon));
        QCOMPARE(image(actions[3]->icon()), image(lineIcon(QStringLiteral("plugin"))));
    }

    void noEntriesWhileTheKindOffersNone()
    {
        fake->on = false;
        QMenu menu;
        NewItemMenu::fill(&menu, kinds, nullptr);
        QCOMPARE(texts(menu), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note")}));
    }

    void onlyTheKindsListed()
    {
        QMenu menu;
        NewItemMenu::fill(&menu, kinds, nullptr, {QStringLiteral("web"), QStringLiteral("markdown")});
        QCOMPARE(texts(menu), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note")}));
        QMenu fakeOnly;
        NewItemMenu::fill(&fakeOnly, kinds, nullptr, {QStringLiteral("fake")});
        QCOMPARE(texts(fakeOnly), (QStringList{QStringLiteral("Notes board"), QStringLiteral("Hello")}));
    }

    void disabledEntries()
    {
        QMenu menu;
        NewItemMenu::fill(&menu, kinds, nullptr, {}, false);
        QCOMPARE(menu.actions().size(), 4);
        for (const QAction *action : menu.actions())
            QVERIFY(!action->isEnabled());
    }

    // An entry passes its choice, as the kind gave it, even after the kind's
    // list changed.
    void anEntryPassesItsChoice()
    {
        std::vector<NewItemChoice> chosen;
        QMenu menu;
        NewItemMenu::fill(&menu, kinds, [&chosen](const NewItemChoice &choice) { chosen.push_back(choice); });
        fake->on = false;
        menu.actions().at(3)->trigger();
        menu.actions().at(1)->trigger();
        QCOMPARE(chosen.size(), std::size_t(2));
        QCOMPARE(chosen[0].kindId, QStringLiteral("fake"));
        QCOMPARE(chosen[0].title, QStringLiteral("Hello"));
        QCOMPARE(chosen[0].config.value(QStringLiteral("plugin")).toString(), QStringLiteral("hello"));
        QCOMPARE(chosen[1].kindId, QStringLiteral("markdown"));
        QCOMPARE(chosen[1].title, kinds.find(QStringLiteral("markdown"))->defaultTitle({}));
    }

    // A plugin's name is shown as written: an & is not a shortcut.
    void ampersandsShown()
    {
        KindRegistry own;
        own.add(std::make_unique<RenamedKind>());
        QMenu menu;
        NewItemMenu::fill(&menu, own, nullptr);
        QCOMPARE(menu.actions().at(0)->text(), QStringLiteral("R&&D board"));
    }

    void nullMenuDoesNothing() { NewItemMenu::fill(nullptr, kinds, nullptr); }
};

QTEST_MAIN(TestNewItemMenu)
#include "tst_new_item_menu.moc"
