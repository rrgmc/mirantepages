// Adapted from mirante-core tests/ui/tst_dialogs.cpp.
//
// Tests the group, project, task, tab group and item dialogs, and the two
// colour choosers: value() keeps the fields a dialog does not show, OK is
// refused while the name is empty, and the item dialog checks the address.
// Also the profile choice of the group, tab group and item dialogs.
// The item dialog runs on fake kinds, so it does not depend on the web kind.
#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourChooser.h"
#include "ui/GroupDialog.h"
#include "ui/ItemDialog.h"
#include "ui/ProfileChooser.h"
#include "ui/ProjectDialog.h"
#include "ui/TabGroupColourChooser.h"
#include "ui/TabGroupDialog.h"
#include "ui/TaskDialog.h"

#include <QComboBox>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTest>
#include <QToolButton>
#include <QUrl>

#include <memory>

using namespace mirantepages;

namespace {

const QString work = QStringLiteral("g-work");
const QString personal = QStringLiteral("g-personal");
const QString backend = QStringLiteral("p-backend");
const QString frontend = QStringLiteral("p-frontend");
const QString oldProject = QStringLiteral("p-old");   // in the trash
const QString home = QStringLiteral("p-home");
const QString fixLogin = QStringLiteral("t-fix-login");
const QString oldTask = QStringLiteral("t-old");     // in the trashed project

// A kind with addresses, as the web kind: http and https, titled by the host.
class AddressKind : public ItemKind
{
public:
    QString id() const override { return QStringLiteral("page"); }
    QString name() const override { return QStringLiteral("Page"); }
    QString iconName() const override { return QStringLiteral("globe"); }
    bool usesProfile() const override { return true; }
    QString address(const QJsonObject &config) const override { return config.value(QStringLiteral("url")).toString(); }
    bool acceptsUrl(const QUrl &url) const override
    {
        return url.isValid() && (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"))
            && !url.host().isEmpty();
    }
    QJsonObject configFromUrl(const QUrl &url) const override
    {
        return QJsonObject{{QStringLiteral("url"), url.toString()}};
    }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &config) const override
    {
        return QUrl(config.value(QStringLiteral("url")).toString()).host();
    }
};

// A kind without addresses, as the Markdown kind.
class NoteKind : public ItemKind
{
public:
    QString id() const override { return QStringLiteral("note"); }
    QString name() const override { return QStringLiteral("Note"); }
    QString iconName() const override { return QStringLiteral("note"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Notes"); }
};

QJsonObject extra() { return QJsonObject{{QStringLiteral("future"), QStringLiteral("kept")}}; }

Group group(const QString &id, const QString &name, int order)
{
    Group g;
    g.id = id;
    g.name = name;
    g.order = order;
    return g;
}

Project project(const QString &id, const QString &groupId, const QString &name, int order,
                const QString &trashedAt = QString())
{
    Project p;
    p.id = id;
    p.groupId = groupId;
    p.name = name;
    p.order = order;
    p.trashedAt = trashedAt;
    return p;
}

Task task(const QString &id, const QString &projectId, const QString &title)
{
    Task t;
    t.id = id;
    t.projectId = projectId;
    t.title = title;
    return t;
}

QString message(const QDialog &dialog)
{
    const auto *label = dialog.findChild<QLabel *>(QStringLiteral("message"));
    return label ? label->text() : QString();
}

QStringList comboTexts(const QComboBox *combo)
{
    QStringList texts;
    for (int i = 0; i < combo->count(); ++i)
        texts << combo->itemText(i);
    return texts;
}

Profile profile(const QString &id, const QString &name)
{
    Profile p;
    p.id = id;
    p.name = name;
    return p;
}

// Stored order; the chooser sorts by name.
std::vector<Profile> someProfiles()
{
    return {profile(QStringLiteral("pr-work"), QStringLiteral("Work")),
            profile(QStringLiteral("pr-default"), QStringLiteral("Default")),
            profile(QStringLiteral("pr-bank"), QStringLiteral("bank"))};
}

ProfileChooser *profileChooser(const QDialog &dialog)
{
    return dialog.findChild<ProfileChooser *>(QStringLiteral("profile"));
}

} // namespace

class TestDialogs : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void group();
    void groupColour();
    void colourChooserWithNone();
    void project();
    void task();
    void tabGroup();
    void tabGroupUnknownColour();
    void tabGroupColourChooser();
    void itemExisting();
    void itemAddress();
    void itemNew();
    void itemWithoutAddress();
    void itemOfUnknownKind();
    void profileChooser();
    void groupProfile();
    void tabGroupProfile();
    void itemProfile();

private:
    Model model;
    KindRegistry kinds;
};

void TestDialogs::initTestCase()
{
    ModelData data;
    // Personal comes first by order, though Work sorts first by name.
    data.groups = {::group(work, QStringLiteral("Work"), 1), ::group(personal, QStringLiteral("Personal"), 0)};
    data.projects = {
        ::project(frontend, work, QStringLiteral("Frontend"), 1),
        ::project(backend, work, QStringLiteral("Backend"), 0),
        ::project(oldProject, work, QStringLiteral("Old"), 2, QStringLiteral("2026-12-01T10:00:00Z")),
        ::project(home, personal, QStringLiteral("Home"), 0),
    };
    data.tasks = {::task(fixLogin, backend, QStringLiteral("Fix login")),
                  ::task(oldTask, oldProject, QStringLiteral("Old task"))};
    model.reset(std::move(data));

    kinds.add(std::make_unique<AddressKind>());
    kinds.add(std::make_unique<NoteKind>());
}

void TestDialogs::group()
{
    Group original = ::group(work, QStringLiteral("Work"), 3);
    original.profile = QStringLiteral("profile-1");
    original.extra = extra();
    GroupDialog dialog(original);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("Edit group"));
    QCOMPARE(dialog.value(), original);

    dialog.setName(QStringLiteral("   "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setName(QStringLiteral(" Office "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Group expected = original;
    expected.name = QStringLiteral("Office");
    QCOMPARE(dialog.value(), expected);

    GroupDialog created{Group()};
    QCOMPARE(created.windowTitle(), QStringLiteral("New group"));
}

void TestDialogs::groupColour()
{
    // Without a colour of its own, the group's palette colour is shown as chosen.
    const Group original = ::group(work, QStringLiteral("Work"), 0);
    GroupDialog dialog(original);
    const QString fallback = groupcolours::fallback(original.id);
    const int fallbackIndex = int(groupcolours::palette().indexOf(fallback));
    QCOMPARE(dialog.colour(), fallback);
    const auto swatch = [&](int i) {
        return dialog.findChild<QToolButton *>(QStringLiteral("colourSwatch%1").arg(i));
    };
    auto *custom = dialog.findChild<QToolButton *>(QStringLiteral("customColour"));
    QVERIFY(swatch(fallbackIndex));
    QVERIFY(custom);
    QVERIFY(dialog.findChild<QToolButton *>(QStringLiteral("otherColour")));
    QVERIFY(!dialog.findChild<QToolButton *>(QStringLiteral("noColour")));
    QVERIFY(swatch(fallbackIndex)->isChecked());
    QVERIFY(!custom->isVisibleTo(&dialog));
    // Nothing chosen: the group stays without a colour of its own.
    QCOMPARE(dialog.value(), original);

    const int other = (fallbackIndex + 1) % int(groupcolours::palette().size());
    swatch(other)->click();
    QVERIFY(swatch(other)->isChecked());
    QVERIFY(!swatch(fallbackIndex)->isChecked());
    QCOMPARE(dialog.value().colour, groupcolours::palette().at(other));

    // A colour outside the palette, as from "Other…", gets its own swatch.
    dialog.setColour(QStringLiteral("#ABCDEF"));
    QCOMPARE(dialog.value().colour, QStringLiteral("#abcdef"));
    QVERIFY(custom->isVisibleTo(&dialog));
    QVERIFY(custom->isChecked());
    QVERIFY(!swatch(other)->isChecked());

    swatch(0)->click();
    QCOMPARE(dialog.value().colour, groupcolours::palette().at(0));
    QVERIFY(!custom->isVisibleTo(&dialog));

    // An invalid colour is ignored.
    dialog.setColour(QStringLiteral("blue"));
    QCOMPARE(dialog.value().colour, groupcolours::palette().at(0));

    // A group with a colour outside the palette opens with the custom swatch.
    Group coloured = original;
    coloured.colour = QStringLiteral("#123456");
    GroupDialog second(coloured);
    QCOMPARE(second.colour(), QStringLiteral("#123456"));
    auto *secondCustom = second.findChild<QToolButton *>(QStringLiteral("customColour"));
    QVERIFY(secondCustom->isVisibleTo(&second));
    QVERIFY(secondCustom->isChecked());
    QCOMPARE(second.value(), coloured);
}

void TestDialogs::colourChooserWithNone()
{
    ColourChooser chooser(true, QStringLiteral("Colour"));
    auto *none = chooser.findChild<QToolButton *>(QStringLiteral("noColour"));
    QVERIFY(none);
    QVERIFY(none->isChecked());
    QVERIFY(chooser.colour().isEmpty());

    QSignalSpy chosen(&chooser, &ColourChooser::colourChosen);
    chooser.findChild<QToolButton *>(QStringLiteral("colourSwatch1"))->click();
    QCOMPARE(chooser.colour(), groupcolours::palette().at(1));
    none->click();
    QVERIFY(chooser.colour().isEmpty());
    QCOMPARE(chosen.count(), 2);
    QVERIFY(chosen.at(1).at(0).toString().isEmpty());

    // setColour() shows a colour without signalling a choice.
    chooser.setColour(QStringLiteral("#00FF00"));
    QCOMPARE(chooser.colour(), QStringLiteral("#00ff00"));
    QCOMPARE(chosen.count(), 2);
}

void TestDialogs::project()
{
    Project original = *model.project(backend);
    original.extra = extra();
    ProjectDialog dialog(original, model);
    QCOMPARE(dialog.value(), original);

    // Every group, in sidebar order.
    auto *groups = dialog.findChild<QComboBox *>(QStringLiteral("group"));
    QVERIFY(groups);
    QCOMPARE(comboTexts(groups), QStringList({QStringLiteral("Personal"), QStringLiteral("Work")}));
    QCOMPARE(groups->currentData().toString(), work);

    dialog.setName(QString());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setName(QStringLiteral(" API "));
    dialog.setGroupId(personal);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Project expected = original;
    expected.name = QStringLiteral("API");
    expected.groupId = personal;
    QCOMPARE(dialog.value(), expected);

    // A group that is not in the model is kept until another is chosen.
    Project lost = original;
    lost.groupId = QStringLiteral("g-gone");
    ProjectDialog lostDialog(lost, model);
    QCOMPARE(lostDialog.value(), lost);
}

void TestDialogs::task()
{
    Task original = *model.task(fixLogin);
    original.order = 4;
    original.extra = extra();
    TabGroup tabGroup;
    tabGroup.id = QStringLiteral("tg-1");
    tabGroup.name = QStringLiteral("Review");
    original.tabGroups.push_back(tabGroup);
    TaskDialog dialog(original, model);
    QCOMPARE(dialog.value(), original);

    // Groups are headings that cannot be chosen; projects in the trash are left out.
    auto *projects = dialog.findChild<QComboBox *>(QStringLiteral("project"));
    QVERIFY(projects);
    QCOMPARE(comboTexts(projects),
             QStringList({QStringLiteral("Personal"), QStringLiteral("    Home"), QStringLiteral("Work"),
                          QStringLiteral("    Backend"), QStringLiteral("    Frontend")}));
    auto *items = qobject_cast<QStandardItemModel *>(projects->model());
    QVERIFY(items);
    QCOMPARE(items->item(0)->flags() & Qt::ItemIsEnabled, Qt::ItemFlags());
    QCOMPARE(projects->currentData().toString(), backend);

    dialog.setTitle(QStringLiteral("  "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setTitle(QStringLiteral("Fix it"));
    dialog.setProjectId(frontend);
    dialog.setState(TaskState::Done);
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Task expected = original;
    expected.title = QStringLiteral("Fix it");
    expected.projectId = frontend;
    expected.state = TaskState::Done;
    QCOMPARE(dialog.value(), expected);

    // A task's own project stays listed while it is in the trash.
    const Task old = *model.task(oldTask);
    TaskDialog oldDialog(old, model);
    auto *oldProjects = oldDialog.findChild<QComboBox *>(QStringLiteral("project"));
    QVERIFY(oldProjects->findData(oldProject) >= 0);
    QCOMPARE(oldDialog.value(), old);
}

void TestDialogs::tabGroup()
{
    TabGroup original;
    original.id = QStringLiteral("tg-1");
    original.name = QStringLiteral("Review");
    original.colour = QStringLiteral("blue");
    original.profile = QStringLiteral("profile-1");
    original.extra = extra();
    Item item;
    item.id = QStringLiteral("i-1");
    item.kind = QStringLiteral("page");
    original.items.push_back(item);
    TabGroupDialog dialog(original);
    QCOMPARE(dialog.value(), original);

    auto *blue = dialog.findChild<QToolButton *>(QStringLiteral("colour.blue"));
    QVERIFY(blue);
    QVERIFY(blue->isChecked());

    dialog.setName(QString());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setName(QStringLiteral(" Reviews "));
    dialog.findChild<QToolButton *>(QStringLiteral("colour.green"))->click();
    QVERIFY(!blue->isChecked());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    TabGroup expected = original;
    expected.name = QStringLiteral("Reviews");
    expected.colour = QStringLiteral("green");
    QCOMPARE(dialog.value(), expected);

    dialog.setColour(QStringLiteral("red"));
    QCOMPARE(dialog.value().colour, QStringLiteral("red"));
}

void TestDialogs::tabGroupUnknownColour()
{
    // An unknown colour name shows no swatch chosen and is kept.
    TabGroup original;
    original.id = QStringLiteral("tg-2");
    original.name = QStringLiteral("Design");
    original.colour = QStringLiteral("magenta");
    TabGroupDialog dialog(original);
    const QList<QToolButton *> swatches = dialog.findChildren<QToolButton *>();
    QCOMPARE(swatches.size(), 9);
    for (const QToolButton *swatch : swatches)
        QVERIFY(!swatch->isChecked());
    QCOMPARE(dialog.value(), original);

    dialog.findChild<QToolButton *>(QStringLiteral("colour.cyan"))->click();
    QCOMPARE(dialog.value().colour, QStringLiteral("cyan"));
}

void TestDialogs::tabGroupColourChooser()
{
    TabGroupColourChooser chooser;
    QCOMPARE(chooser.colour(), QStringLiteral("grey"));
    const QList<QToolButton *> swatches = chooser.findChildren<QToolButton *>();
    QCOMPARE(swatches.size(), int(tabgroupcolours::names().size()));
    for (int i = 0; i < swatches.size(); ++i) {
        QCOMPARE(swatches.at(i)->objectName(), QStringLiteral("colour.") + tabgroupcolours::names().at(i));
        QVERIFY(!swatches.at(i)->icon().isNull());
        QCOMPARE(swatches.at(i)->isChecked(), i == 0);
    }

    QSignalSpy chosen(&chooser, &TabGroupColourChooser::colourChosen);
    swatches.at(3)->click();
    QCOMPARE(chooser.colour(), tabgroupcolours::names().at(3));
    QCOMPARE(chosen.count(), 1);
    QCOMPARE(chosen.at(0).at(0).toString(), tabgroupcolours::names().at(3));
    // One is always chosen: clicking the chosen swatch keeps it.
    swatches.at(3)->click();
    QVERIFY(swatches.at(3)->isChecked());
    QCOMPARE(chosen.count(), 2);

    chooser.setColour(QStringLiteral("unknown"));
    QCOMPARE(chooser.colour(), QStringLiteral("unknown"));
    for (const QToolButton *swatch : swatches)
        QVERIFY(!swatch->isChecked());
    chooser.setColour(QStringLiteral("purple"));
    QVERIFY(chooser.findChild<QToolButton *>(QStringLiteral("colour.purple"))->isChecked());
    // setColour() signals no choice.
    QCOMPARE(chosen.count(), 2);
}

void TestDialogs::itemExisting()
{
    Item original;
    original.id = QStringLiteral("i-1");
    original.kind = QStringLiteral("page");
    original.title = QStringLiteral("Merge request");
    original.titleFromPage = true;
    original.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/mr/1")},
                                  {QStringLiteral("zoom"), 1.5}};
    original.profile = QStringLiteral("profile-1");
    original.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
    original.source = QStringLiteral("extension");
    original.extra = extra();
    ItemDialog dialog(original, kinds, false);
    QVERIFY(dialog.hasAddress());
    QCOMPARE(dialog.findChild<QLineEdit *>(QStringLiteral("address"))->text(),
             QStringLiteral("https://example.com/mr/1"));
    // Nothing edited: the title still follows the page.
    QCOMPARE(dialog.value(), original);

    // An existing item refuses an empty title.
    dialog.setTitle(QString());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    // Renaming clears titleFromPage.
    dialog.setTitle(QStringLiteral(" My MR "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = original;
    expected.title = QStringLiteral("My MR");
    expected.titleFromPage = false;
    QCOMPARE(dialog.value(), expected);
}

void TestDialogs::itemAddress()
{
    Item original;
    original.id = QStringLiteral("i-1");
    original.kind = QStringLiteral("page");
    original.title = QStringLiteral("Merge request");
    original.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/mr/1")},
                                  {QStringLiteral("zoom"), 1.5}};
    ItemDialog dialog(original, kinds, false);

    // Addresses the kind does not accept are refused, with a line saying why.
    for (const QString &bad : {QStringLiteral("ftp://example.com/file"), QStringLiteral("mailto:someone@example.com"),
                               QStringLiteral("http://")}) {
        dialog.setAddress(bad);
        dialog.accept();
        QVERIFY2(dialog.result() == QDialog::Rejected, qPrintable(bad));
        QVERIFY(!message(dialog).isEmpty());
        // The configuration keeps the address it had.
        QCOMPARE(dialog.value().config, original.config);
    }
    dialog.setAddress(QString());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));

    // A good address changes the config through configFromUrl(), keeping
    // its other keys; the title stays.
    dialog.setAddress(QStringLiteral("  https://example.org/mr/2  "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    const Item edited = dialog.value();
    QCOMPARE(edited.config.value(QStringLiteral("url")).toString(), QStringLiteral("https://example.org/mr/2"));
    QCOMPARE(edited.config.value(QStringLiteral("zoom")).toDouble(), 1.5);
    QCOMPARE(edited.title, original.title);

    // An address without a scheme is read as the user means it.
    ItemDialog plain(original, kinds, false);
    plain.setAddress(QStringLiteral("example.net"));
    plain.accept();
    QCOMPARE(plain.result(), int(QDialog::Accepted));
    QCOMPARE(QUrl(plain.value().config.value(QStringLiteral("url")).toString()).host(),
             QStringLiteral("example.net"));
}

void TestDialogs::itemNew()
{
    Item fresh;
    fresh.id = QStringLiteral("i-new");
    fresh.kind = QStringLiteral("page");
    ItemDialog dialog(fresh, kinds, true);
    QVERIFY(dialog.hasAddress());

    // A new item needs an address.
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    // With the title left empty, it takes the kind's default title.
    dialog.setAddress(QStringLiteral("https://docs.example.com/guide"));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = fresh;
    expected.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://docs.example.com/guide")}};
    expected.title = QStringLiteral("docs.example.com");
    QCOMPARE(dialog.value(), expected);
    QCOMPARE(dialog.findChild<QLineEdit *>(QStringLiteral("title"))->placeholderText(),
             QStringLiteral("docs.example.com"));

    // A typed title wins.
    dialog.setTitle(QStringLiteral("Guide"));
    QCOMPARE(dialog.value().title, QStringLiteral("Guide"));
}

void TestDialogs::itemWithoutAddress()
{
    Item note;
    note.id = QStringLiteral("i-note");
    note.kind = QStringLiteral("note");
    note.config = QJsonObject{{QStringLiteral("text"), QStringLiteral("# Hello")}};
    ItemDialog dialog(note, kinds, true);
    QVERIFY(!dialog.hasAddress());
    QVERIFY(!dialog.findChild<QLineEdit *>(QStringLiteral("address")));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = note;
    expected.title = QStringLiteral("Notes");
    QCOMPARE(dialog.value(), expected);

    // An existing one refuses an empty title.
    Item titled = expected;
    ItemDialog edit(titled, kinds, false);
    edit.setTitle(QString());
    edit.accept();
    QCOMPARE(edit.result(), int(QDialog::Rejected));
}

void TestDialogs::itemOfUnknownKind()
{
    Item video;
    video.id = QStringLiteral("i-video");
    video.kind = QStringLiteral("video");
    video.title = QStringLiteral("Talk");
    video.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/talk")}};
    video.extra = extra();
    ItemDialog dialog(video, kinds, false);
    QVERIFY(!dialog.hasAddress());
    QCOMPARE(dialog.value(), video);

    dialog.setTitle(QStringLiteral("Keynote"));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = video;
    expected.title = QStringLiteral("Keynote");
    QCOMPARE(dialog.value(), expected);
}

void TestDialogs::profileChooser()
{
    ProfileChooser chooser(someProfiles(), QStringLiteral("Workspace default (Default)"));
    QCOMPARE(comboTexts(&chooser), (QStringList{QStringLiteral("Workspace default (Default)"),
                                                QStringLiteral("bank"), QStringLiteral("Default"),
                                                QStringLiteral("Work")}));
    QCOMPARE(chooser.currentIndex(), 0);
    QVERIFY(chooser.profile().isEmpty());

    chooser.setProfile(QStringLiteral("pr-work"));
    QCOMPARE(chooser.currentText(), QStringLiteral("Work"));
    QCOMPARE(chooser.profile(), QStringLiteral("pr-work"));

    chooser.setCurrentIndex(1);
    QCOMPARE(chooser.profile(), QStringLiteral("pr-bank"));

    chooser.setProfile(QString());
    QCOMPARE(chooser.currentIndex(), 0);
    QVERIFY(chooser.profile().isEmpty());

    // A profile the workspace does not list is kept until another is chosen.
    chooser.setProfile(QStringLiteral("pr-gone"));
    QCOMPARE(chooser.currentText(), QStringLiteral("Unknown profile"));
    QCOMPARE(chooser.profile(), QStringLiteral("pr-gone"));
    chooser.setProfile(QStringLiteral("pr-default"));
    QCOMPARE(chooser.profile(), QStringLiteral("pr-default"));
}

void TestDialogs::groupProfile()
{
    Group original = ::group(work, QStringLiteral("Work"), 0);
    original.profile = QStringLiteral("pr-bank");
    original.extra = extra();

    // Without profiles there is no choice, and the profile is kept.
    GroupDialog plain(original);
    QVERIFY(!::profileChooser(plain));
    plain.setProfile(QStringLiteral("pr-work"));
    QCOMPARE(plain.value(), original);

    GroupDialog dialog(original, someProfiles(), QStringLiteral("Workspace default (Default)"));
    ProfileChooser *chooser = ::profileChooser(dialog);
    QVERIFY(chooser);
    QCOMPARE(chooser->itemText(0), QStringLiteral("Workspace default (Default)"));
    QCOMPARE(chooser->profile(), QStringLiteral("pr-bank"));
    QCOMPARE(dialog.value(), original);

    dialog.setProfile(QStringLiteral("pr-work"));
    Group expected = original;
    expected.profile = QStringLiteral("pr-work");
    QCOMPARE(dialog.value(), expected);

    dialog.setProfile(QString());
    expected.profile.clear();
    QCOMPARE(dialog.value(), expected);

    // An unknown profile is kept as it is.
    Group unknown = original;
    unknown.profile = QStringLiteral("pr-gone");
    GroupDialog withUnknown(unknown, someProfiles(), QStringLiteral("Workspace default (Default)"));
    QCOMPARE(withUnknown.value(), unknown);
}

void TestDialogs::tabGroupProfile()
{
    TabGroup original;
    original.id = QStringLiteral("tg-1");
    original.name = QStringLiteral("Reviews");
    original.colour = QStringLiteral("blue");
    original.extra = extra();

    TabGroupDialog plain(original);
    QVERIFY(!::profileChooser(plain));
    QCOMPARE(plain.value(), original);

    TabGroupDialog dialog(original, someProfiles(), QStringLiteral("Same as group (Work)"));
    ProfileChooser *chooser = ::profileChooser(dialog);
    QVERIFY(chooser);
    QCOMPARE(chooser->itemText(0), QStringLiteral("Same as group (Work)"));
    QCOMPARE(chooser->currentIndex(), 0);
    QCOMPARE(dialog.value(), original);

    dialog.setProfile(QStringLiteral("pr-default"));
    TabGroup expected = original;
    expected.profile = QStringLiteral("pr-default");
    QCOMPARE(dialog.value(), expected);
}

void TestDialogs::itemProfile()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("Bank");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://bank.example/")}};
    page.profile = QStringLiteral("pr-bank");
    page.extra = extra();

    // Without profiles there is no choice.
    ItemDialog plain(page, kinds, false);
    QVERIFY(!plain.hasProfile());
    QVERIFY(!::profileChooser(plain));
    QCOMPARE(plain.value(), page);

    ItemDialog dialog(page, kinds, false, someProfiles(), QStringLiteral("Same as tab group (Work)"));
    QVERIFY(dialog.hasProfile());
    ProfileChooser *chooser = ::profileChooser(dialog);
    QVERIFY(chooser);
    QCOMPARE(chooser->itemText(0), QStringLiteral("Same as tab group (Work)"));
    QCOMPARE(chooser->profile(), QStringLiteral("pr-bank"));
    QCOMPARE(dialog.value(), page);

    dialog.setProfile(QString());
    Item expected = page;
    expected.profile.clear();
    QCOMPARE(dialog.value(), expected);

    // A new item gets the chosen profile.
    Item created;
    created.kind = QStringLiteral("page");
    ItemDialog fresh(created, kinds, true, someProfiles(), QStringLiteral("Same as tab group (Work)"));
    fresh.setAddress(QStringLiteral("https://work.example/"));
    fresh.setProfile(QStringLiteral("pr-work"));
    fresh.accept();
    QCOMPARE(fresh.result(), int(QDialog::Accepted));
    QCOMPARE(fresh.value().profile, QStringLiteral("pr-work"));

    // A kind that does not use a profile has no choice.
    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false, someProfiles(), QStringLiteral("Same as tab group (Work)"));
    QVERIFY(!noteDialog.hasProfile());
    QVERIFY(!::profileChooser(noteDialog));

    // Nor does a kind this build does not know.
    Item video = note;
    video.kind = QStringLiteral("video");
    ItemDialog videoDialog(video, kinds, false, someProfiles(), QStringLiteral("Same as tab group (Work)"));
    QVERIFY(!videoDialog.hasProfile());
}

QTEST_MAIN(TestDialogs)
#include "tst_dialogs.moc"
