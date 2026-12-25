// Adapted from mirante-core tests/ui/tst_dialogs.cpp.
//
// Tests the group, project, task, tab group, focus tab group and item
// dialogs, and the two
// colour choosers: value() keeps the fields a dialog does not show, OK is
// refused while the name is empty, and the item dialog checks the address.
// Also the profile choice of the group, tab group and item dialogs.
// The item dialog runs on fake kinds, so it does not depend on the web kind.
// Then the browser extension's section of the settings dialog: the host's
// state, Register and Unregister, and the extension's state. Then the plugin
// install dialog's actions, its downgrade question, the hosts and
// permissions an update changes, the meanings of permissions, the line for
// fetch without hosts, and a check with an error; and the
// settings dialog's Plugins section.
#include "../support/TestRegistry.h"
#include "Version.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/base/HostRegistration.h"
#include "plugins/PluginLibrary.h"
#include "ui/ColourChooser.h"
#include "ui/FocusGroupDialog.h"
#include "ui/GroupDialog.h"
#include "ui/ItemDialog.h"
#include "ui/ItemIcons.h"
#include "ui/PluginInstallDialog.h"
#include "ui/ProfileChooser.h"
#include "ui/ProjectDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/TabGroupColourChooser.h"
#include "ui/TabGroupDialog.h"
#include "ui/TaskDialog.h"
#include "web/ChromeVersion.h"

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QLocalSocket>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QTemporaryDir>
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
    bool hasMobileVersion() const override { return true; }
    bool hasNewerChrome() const override { return true; }
    bool hasBrowserOnly() const override { return true; }
    bool hasAutoRefresh() const override { return true; }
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

// The browser extension's section: a host in a temporary folder, its
// manifest in another, and on Windows a registry key under the tests' key.
const QString extensionId = QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg");

struct ExtensionFixture {
    QTemporaryDir dir;
    DeviceSettings settings{dir.filePath(QStringLiteral("settings.ini"))};

    QString hostPath() const { return dir.filePath(QStringLiteral("app/mirantepages-host")); }
    QString manifestFolder() const { return dir.filePath(QStringLiteral("hosts")); }

    bool makeHost() const
    {
        QDir().mkpath(QFileInfo(hostPath()).path());
        QFile file(hostPath());
        return file.open(QIODevice::WriteOnly) && file.write("host") == 4;
    }

    std::unique_ptr<platform::HostRegistration> registration(const QString &host) const
    {
        auto made = std::make_unique<platform::HostRegistration>(QStringLiteral("com.rrgmc.mirantepages"),
                                                                 extensionId, host);
        made->setManifestFolder(manifestFolder());
        made->setRegistryKey(test::testRegistryKey(QStringLiteral("dialogs")));
        return made;
    }

    ~ExtensionFixture() { test::removeTestRegistryKey(QStringLiteral("dialogs")); }
};

QLabel *extensionLabel(const QDialog &dialog, const QString &name)
{
    return dialog.findChild<QLabel *>(name);
}

QPushButton *extensionButton(const QDialog &dialog, const QString &name)
{
    return dialog.findChild<QPushButton *>(name);
}

// A unique name for a listening server, so tests never meet the app's.
QString testServerName()
{
    return QStringLiteral("mirantepages-tst-dialogs-%1").arg(QCoreApplication::applicationPid());
}

// The line of a hello from the extension.
QByteArray helloLine(const QString &version)
{
    const QJsonObject hello{{QStringLiteral("type"), QStringLiteral("hello")},
                            {QStringLiteral("id"), QStringLiteral("1")},
                            {QStringLiteral("protocol"), 1},
                            {QStringLiteral("extensionVersion"), version}};
    return QJsonDocument(hello).toJson(QJsonDocument::Compact) + '\n';
}

} // namespace

class TestDialogs : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void group();
    void groupMessageHasRoom();
    void groupColour();
    void colourChooserWithNone();
    void project();
    void task();
    void tabGroup();
    void tabGroupUnknownColour();
    void focusGroup();
    void focusGroupOkAndCancel();
    void focusGroupGroup();
    void tabGroupColourChooser();
    void itemExisting();
    void itemTitlePrefix();
    void itemShortcut();
    void itemAddress();
    void itemNew();
    void itemWithoutAddress();
    void itemOfUnknownKind();
    void profileChooser();
    void groupProfile();
    void tabGroupProfile();
    void itemProfile();
    void itemMobileVersion();
    void itemNewerChrome();
    void itemBrowserOnly();
    void itemAdvancedTab();
    void itemFieldsHaveRoom();
    void itemAutoRefresh();
    void settingsWithoutExtension();
    void settingsHostStates();
    void settingsRegisterAndUnregister();
    void settingsRegisterFails();
    void settingsNotConnected();
    void settingsListening();
    void settingsConnected();
    void settingsTextsFit();
    void pluginInstallActions();
    void pluginInstallDowngradeAsks();
    void pluginInstallMarksChanges();
    void pluginInstallPermissionMeanings();
    void pluginInstallFetchWithoutHosts();
    void pluginInstallError();
    void settingsPlugins();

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

// The message, shown under wrapped help text after the dialog was built,
// keeps its room: the dialog is as tall as its layout needs at its width.
void TestDialogs::groupMessageHasRoom()
{
    GroupDialog dialog(::group(work, QStringLiteral("Work"), 3));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QVERIFY(dialog.height() >= dialog.layout()->totalHeightForWidth(dialog.width()));
    dialog.setName(QStringLiteral("   "));
    dialog.accept();
    QVERIFY(!message(dialog).isEmpty());
    QTRY_VERIFY(dialog.height() >= dialog.layout()->totalHeightForWidth(dialog.width()));
    dialog.close();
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

    // No colour at first: None is chosen.
    auto *noColour = dialog.findChild<QToolButton *>(QStringLiteral("noColour"));
    QVERIFY(noColour);
    QVERIFY(noColour->isChecked());
    QVERIFY(dialog.findChild<QToolButton *>(QStringLiteral("otherColour")));

    dialog.setTitle(QStringLiteral("Fix it"));
    dialog.setProjectId(frontend);
    dialog.setState(TaskState::Done);
    dialog.setColour(QStringLiteral("#12AB34"));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Task expected = original;
    expected.title = QStringLiteral("Fix it");
    expected.projectId = frontend;
    expected.state = TaskState::Done;
    expected.colour = QStringLiteral("#12ab34");
    QCOMPARE(dialog.value(), expected);

    // A colour shows as chosen, and None clears it.
    TaskDialog coloured(expected, model);
    QVERIFY(coloured.findChild<QToolButton *>(QStringLiteral("customColour"))->isChecked());
    QCOMPARE(coloured.value(), expected);
    coloured.findChild<QToolButton *>(QStringLiteral("noColour"))->click();
    QVERIFY(coloured.value().colour.isEmpty());

    // An invalid stored colour shows as None and is kept until one is chosen.
    Task odd = original;
    odd.colour = QStringLiteral("teal");
    TaskDialog oddDialog(odd, model);
    QVERIFY(oddDialog.findChild<QToolButton *>(QStringLiteral("noColour"))->isChecked());
    QCOMPARE(oddDialog.value(), odd);
    oddDialog.findChild<QToolButton *>(QStringLiteral("colourSwatch1"))->click();
    QCOMPARE(oddDialog.value().colour, groupcolours::palette().at(1));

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

void TestDialogs::focusGroup()
{
    FocusGroup original;
    original.id = QStringLiteral("fg-1");
    original.name = QStringLiteral("Release week");
    original.colour = QStringLiteral("blue");
    original.order = 3;
    original.items = {QStringLiteral("i-1"), QStringLiteral("i-2")};
    original.extra = extra();
    FocusGroupDialog dialog(original, model);
    QCOMPARE(dialog.value(), original);
    // Name and colour only: no profile.
    QVERIFY(!dialog.findChild<ProfileChooser *>());

    auto *blue = dialog.findChild<QToolButton *>(QStringLiteral("colour.blue"));
    QVERIFY(blue);
    QVERIFY(blue->isChecked());

    // The name is required.
    dialog.setName(QStringLiteral("  "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setName(QStringLiteral(" Release "));
    dialog.findChild<QToolButton *>(QStringLiteral("colour.green"))->click();
    QVERIFY(!blue->isChecked());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    FocusGroup expected = original;
    expected.name = QStringLiteral("Release");
    expected.colour = QStringLiteral("green");
    QCOMPARE(dialog.value(), expected);

    dialog.setColour(QStringLiteral("#12ab34"));
    QCOMPARE(dialog.value().colour, QStringLiteral("#12ab34"));
}

void TestDialogs::focusGroupGroup()
{
    // "No group" first, then the groups in sidebar order.
    FocusGroup original;
    original.id = QStringLiteral("fg-3");
    original.name = QStringLiteral("Today");
    FocusGroupDialog dialog(original, model);
    auto *combo = dialog.findChild<QComboBox *>(QStringLiteral("group"));
    QVERIFY(combo);
    QCOMPARE(combo->count(), 3);
    QCOMPARE(combo->itemText(0), QStringLiteral("No group (All Groups only)"));
    QCOMPARE(combo->itemText(1), QStringLiteral("Personal"));
    QCOMPARE(combo->itemText(2), QStringLiteral("Work"));
    QCOMPARE(dialog.value().group, QString());

    dialog.setGroup(work);
    QCOMPARE(dialog.value().group, work);
    dialog.setGroup(QString());
    QCOMPARE(dialog.value().group, QString());

    // A group of its own shows chosen.
    original.group = personal;
    FocusGroupDialog grouped(original, model);
    QCOMPARE(grouped.value().group, personal);
    QCOMPARE(grouped.findChild<QComboBox *>(QStringLiteral("group"))->currentText(), QStringLiteral("Personal"));

    // An unknown group is kept.
    original.group = QStringLiteral("g-gone");
    FocusGroupDialog unknown(original, model);
    QCOMPARE(unknown.value(), original);
}

void TestDialogs::focusGroupOkAndCancel()
{
    // A new one: its title, and the OK and Cancel buttons.
    FocusGroup fresh;
    fresh.id = QStringLiteral("fg-2");
    FocusGroupDialog dialog(fresh, model);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("New focus tab group"));
    QCOMPARE(dialog.value().colour, QStringLiteral("grey"));
    auto *buttons = dialog.findChild<QDialogButtonBox *>();
    QVERIFY(buttons);

    // OK with no name is refused.
    buttons->button(QDialogButtonBox::Ok)->click();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!message(dialog).isEmpty());

    dialog.setName(QStringLiteral("Today"));
    buttons->button(QDialogButtonBox::Ok)->click();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.value().name, QStringLiteral("Today"));

    FocusGroup named = fresh;
    named.name = QStringLiteral("Today");
    FocusGroupDialog edit(named, model);
    QCOMPARE(edit.windowTitle(), QStringLiteral("Edit focus tab group"));
    edit.setName(QStringLiteral("Tomorrow"));
    edit.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel)->click();
    QCOMPARE(edit.result(), int(QDialog::Rejected));
}

void TestDialogs::tabGroupUnknownColour()
{
    // An unknown colour name shows no swatch chosen and is kept.
    TabGroup original;
    original.id = QStringLiteral("tg-2");
    original.name = QStringLiteral("Design");
    original.colour = QStringLiteral("magenta");
    TabGroupDialog dialog(original);
    // Chrome's nine swatches, the custom swatch and "Other…".
    const QList<QToolButton *> swatches = dialog.findChildren<QToolButton *>();
    QCOMPARE(swatches.size(), 11);
    for (const QToolButton *swatch : swatches)
        QVERIFY(!swatch->isChecked());
    QCOMPARE(dialog.value(), original);

    // A "#rrggbb" colour is kept as chosen.
    dialog.setColour(QStringLiteral("#12ab34"));
    QCOMPARE(dialog.value().colour, QStringLiteral("#12ab34"));

    dialog.findChild<QToolButton *>(QStringLiteral("colour.cyan"))->click();
    QCOMPARE(dialog.value().colour, QStringLiteral("cyan"));
}

void TestDialogs::tabGroupColourChooser()
{
    TabGroupColourChooser chooser;
    QCOMPARE(chooser.colour(), QStringLiteral("grey"));
    QList<QToolButton *> swatches;
    for (QToolButton *button : chooser.findChildren<QToolButton *>())
        if (button->objectName().startsWith(QStringLiteral("colour.")))
            swatches << button;
    QCOMPARE(swatches.size(), int(tabgroupcolours::names().size()));
    auto *custom = chooser.findChild<QToolButton *>(QStringLiteral("customColour"));
    QVERIFY(custom);
    QVERIFY(custom->isHidden());
    QVERIFY(chooser.findChild<QToolButton *>(QStringLiteral("otherColour")));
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
    QVERIFY(!custom->isChecked());
    chooser.setColour(QStringLiteral("purple"));
    QVERIFY(chooser.findChild<QToolButton *>(QStringLiteral("colour.purple"))->isChecked());
    // setColour() signals no choice.
    QCOMPARE(chosen.count(), 2);

    // A "#rrggbb" colour shows in the custom swatch, checked.
    chooser.setColour(QStringLiteral("#12AB34"));
    QCOMPARE(chooser.colour(), QStringLiteral("#12ab34"));
    QVERIFY(!custom->isHidden());
    QVERIFY(custom->isChecked());
    for (const QToolButton *swatch : swatches)
        QVERIFY(!swatch->isChecked());
    // Choosing a Chrome colour hides it again; clicking it chooses it.
    swatches.at(1)->click();
    QVERIFY(custom->isHidden());
    QCOMPARE(chooser.colour(), tabgroupcolours::names().at(1));
    chooser.setColour(QStringLiteral("#12ab34"));
    custom->click();
    QCOMPARE(chooser.colour(), QStringLiteral("#12ab34"));
    QCOMPARE(chosen.count(), 4);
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

// The prefix is kept apart from the title, so a title that follows the page
// goes on following it (decision 0103).
void TestDialogs::itemTitlePrefix()
{
    Item original;
    original.id = QStringLiteral("i-1");
    original.kind = QStringLiteral("page");
    original.title = QStringLiteral("Merge request");
    original.titleFromPage = true;
    original.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/mr/1")}};
    ItemDialog dialog(original, kinds, false);
    auto *prefix = dialog.findChild<QLineEdit *>(QStringLiteral("titlePrefix"));
    QVERIFY(prefix);
    QVERIFY(prefix->text().isEmpty());

    dialog.setTitlePrefix(QStringLiteral("  REVIEW "));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = original;
    expected.titlePrefix = QStringLiteral("REVIEW");
    QCOMPARE(dialog.value(), expected);
    QVERIFY(dialog.value().titleFromPage);

    // An item with a prefix shows it, and clearing it removes the field.
    ItemDialog again(expected, kinds, false);
    QCOMPARE(again.findChild<QLineEdit *>(QStringLiteral("titlePrefix"))->text(), QStringLiteral("REVIEW"));
    again.setTitlePrefix(QString());
    QCOMPARE(again.value(), original);
}

// The Shortcut row shows only with a check, and refuses keys without a
// modifier, standard keys and keys the check names a user of (decision 0104).
void TestDialogs::itemShortcut()
{
    Item original;
    original.id = QStringLiteral("i-1");
    original.kind = QStringLiteral("page");
    original.title = QStringLiteral("Jira");
    original.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/jira")}};
    {
        ItemDialog dialog(original, kinds, false);
        QVERIFY(!dialog.hasShortcut());
        QVERIFY(!dialog.findChild<QKeySequenceEdit *>(QStringLiteral("shortcut")));
    }

    const QKeySequence taken(Qt::CTRL | Qt::ALT | Qt::Key_K);
    ItemDialog dialog(original, kinds, false);
    dialog.setShortcutCheck([taken](const QKeySequence &keys) {
        return keys == taken ? QStringLiteral("These keys open Wiki already.") : QString();
    });
    QVERIFY(dialog.hasShortcut());
    QCOMPARE(dialog.value(), original);

    const auto refused = [&dialog](const QKeySequence &keys) {
        dialog.setResult(QDialog::Rejected);
        dialog.setShortcut(keys);
        dialog.accept();
        return dialog.result() == QDialog::Rejected && !dialog.message().isEmpty();
    };
    QVERIFY(refused(QKeySequence(Qt::Key_J)));
    QVERIFY(refused(QKeySequence(Qt::SHIFT | Qt::Key_J)));
    QVERIFY(refused(QKeySequence(QKeySequence::Copy)));
    QVERIFY(refused(taken));
    QCOMPARE(dialog.message(), QStringLiteral("These keys open Wiki already."));

    const QKeySequence keys(Qt::CTRL | Qt::ALT | Qt::Key_J);
    QVERIFY(!refused(keys));
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    Item expected = original;
    expected.shortcut = QStringLiteral("Ctrl+Alt+J");
    QCOMPARE(dialog.value(), expected);
    // A function key alone is allowed.
    QVERIFY(!refused(QKeySequence(Qt::Key_F9)));

    // The keys the item has as it opens are kept, even when the check
    // names a user, as edits on two computers can make.
    Item holding = original;
    holding.shortcut = QStringLiteral("Ctrl+Alt+K");
    ItemDialog kept(holding, kinds, false);
    kept.setShortcutCheck([taken](const QKeySequence &keys) {
        return keys == taken ? QStringLiteral("These keys open Wiki already.") : QString();
    });
    QCOMPARE(kept.findChild<QKeySequenceEdit *>(QStringLiteral("shortcut"))->keySequence(), taken);
    kept.accept();
    QCOMPARE(kept.result(), int(QDialog::Accepted));
    QCOMPARE(kept.value(), holding);
    // Clearing the field removes the keys.
    kept.setShortcut(QKeySequence());
    QVERIFY(kept.value().shortcut.isEmpty());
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

// The check box sets or removes config.mobile, for kinds with a mobile
// version only, and keeps the other keys.
void TestDialogs::itemMobileVersion()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("News");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://news.example/")},
                              {QStringLiteral("zoom"), 1.5}};

    ItemDialog dialog(page, kinds, false);
    QVERIFY(dialog.hasMobileVersion());
    auto *box = dialog.findChild<QAbstractButton *>(QStringLiteral("mobileVersion"));
    QVERIFY(box);
    QVERIFY(!box->isChecked());
    // Untouched, the config stays as it was.
    QCOMPARE(dialog.value(), page);

    dialog.setMobileVersion(true);
    QCOMPARE(dialog.value().config,
             (QJsonObject{{QStringLiteral("url"), QStringLiteral("https://news.example/")},
                          {QStringLiteral("zoom"), 1.5},
                          {QStringLiteral("mobile"), true}}));
    // The address can change with it.
    dialog.setAddress(QStringLiteral("https://news.example/today"));
    QCOMPARE(dialog.value().config.value(QStringLiteral("url")).toString(), QStringLiteral("https://news.example/today"));
    QVERIFY(dialog.value().config.value(QStringLiteral("mobile")).toBool());

    // An item in the mobile version starts checked; unchecking removes the
    // key.
    Item mobile = page;
    mobile.config.insert(QStringLiteral("mobile"), true);
    ItemDialog edit(mobile, kinds, false);
    QVERIFY(edit.findChild<QAbstractButton *>(QStringLiteral("mobileVersion"))->isChecked());
    QCOMPARE(edit.value(), mobile);
    edit.setMobileVersion(false);
    QCOMPARE(edit.value().config, page.config);

    // A new item can start in the mobile version.
    Item created;
    created.kind = QStringLiteral("page");
    ItemDialog fresh(created, kinds, true);
    fresh.setAddress(QStringLiteral("https://news.example/"));
    fresh.setMobileVersion(true);
    fresh.accept();
    QCOMPARE(fresh.result(), int(QDialog::Accepted));
    QVERIFY(fresh.value().config.value(QStringLiteral("mobile")).toBool());

    // Kinds without a mobile version, or unknown to this build, have no box.
    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false);
    QVERIFY(!noteDialog.hasMobileVersion());
    QVERIFY(!noteDialog.findChild<QAbstractButton *>(QStringLiteral("mobileVersion")));
    Item video = note;
    video.kind = QStringLiteral("video");
    ItemDialog videoDialog(video, kinds, false);
    QVERIFY(!videoDialog.hasMobileVersion());
}

// The mobile version, the newer Chrome version and the Reload row are on
// the Advanced tab; the title and the address are on General. A kind with
// no advanced setting has no tabs.
void TestDialogs::itemAdvancedTab()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("News");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://news.example/")}};

    ItemDialog dialog(page, kinds, false);
    auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("tabs"));
    QVERIFY(tabs);
    QCOMPARE(tabs->count(), 2);
    QCOMPARE(tabs->tabText(0), QStringLiteral("General"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Advanced"));
    QCOMPARE(tabs->currentIndex(), 0);
    QWidget *advanced = tabs->widget(1);
    QWidget *general = tabs->widget(0);
    for (const char *name : {"mobileVersion", "newerChrome", "browserOnly", "autoRefresh"}) {
        auto *widget = dialog.findChild<QWidget *>(QLatin1String(name));
        QVERIFY2(widget, name);
        QVERIFY2(advanced->isAncestorOf(widget), name);
    }
    for (const char *name : {"title", "address"}) {
        auto *widget = dialog.findChild<QWidget *>(QLatin1String(name));
        QVERIFY2(widget, name);
        QVERIFY2(general->isAncestorOf(widget), name);
    }

    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false);
    QVERIFY(!noteDialog.findChild<QTabWidget *>(QStringLiteral("tabs")));
}

// Every row of the General tab has the height it asks for as the dialog
// shows, with the rows added after it was built: Icon, its host's box and
// Shortcut. macOS keeps the size a window shows with.
void TestDialogs::itemFieldsHaveRoom()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("Merge request");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/mr/1")}};

    ItemIcons icons(model, kinds, nullptr);
    ItemDialog dialog(page, kinds, false, someProfiles(), QStringLiteral("Same as tab group (Work)"));
    dialog.setShortcutCheck([](const QKeySequence &) { return QString(); });
    dialog.setItemIcons(&icons, QJsonObject());
    // No events run between show() and the check, as none run before macOS
    // shows the window.
    dialog.show();
    for (const char *name : {"title", "titlePrefix", "address", "icon", "iconForHost", "profile", "shortcut"}) {
        auto *widget = dialog.findChild<QWidget *>(QLatin1String(name));
        QVERIFY2(widget, name);
        QVERIFY2(widget->height() >= widget->sizeHint().height(), name);
    }
    dialog.close();
}

// The check box sets or removes config.newerChrome, for kinds that can
// report a newer Chrome version only, and keeps the other keys.
void TestDialogs::itemNewerChrome()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("Chat");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://chat.example/")},
                              {QStringLiteral("mobile"), true}};

    ItemDialog dialog(page, kinds, false);
    QVERIFY(dialog.hasNewerChrome());
    auto *box = dialog.findChild<QAbstractButton *>(QStringLiteral("newerChrome"));
    QVERIFY(box);
    QVERIFY(!box->isChecked());
    // It names the version it reports.
    QVERIFY(box->text().contains(QString::number(estimatedStableChromeMajor(QDate::currentDate()))));
    QCOMPARE(dialog.value(), page);

    dialog.setNewerChrome(true);
    QCOMPARE(dialog.value().config,
             (QJsonObject{{QStringLiteral("url"), QStringLiteral("https://chat.example/")},
                          {QStringLiteral("mobile"), true},
                          {QStringLiteral("newerChrome"), true}}));

    // An item that reports it starts checked; unchecking removes the key.
    Item newer = page;
    newer.config.insert(QStringLiteral("newerChrome"), true);
    ItemDialog edit(newer, kinds, false);
    QVERIFY(edit.findChild<QAbstractButton *>(QStringLiteral("newerChrome"))->isChecked());
    QCOMPARE(edit.value(), newer);
    edit.setNewerChrome(false);
    QCOMPARE(edit.value().config, page.config);

    // Kinds that cannot report it have no box.
    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false);
    QVERIFY(!noteDialog.hasNewerChrome());
    QVERIFY(!noteDialog.findChild<QAbstractButton *>(QStringLiteral("newerChrome")));
}

// The check box sets or removes config.browserOnly, for kinds that can open
// only in the browser, and keeps the other keys.
void TestDialogs::itemBrowserOnly()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("Console");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://console.example/")},
                              {QStringLiteral("mobile"), true}};

    ItemDialog dialog(page, kinds, false);
    auto *box = dialog.findChild<QAbstractButton *>(QStringLiteral("browserOnly"));
    QVERIFY(box);
    QVERIFY(!box->isChecked());
    QCOMPARE(dialog.value(), page);
    box->setChecked(true);
    QCOMPARE(dialog.value().config,
             (QJsonObject{{QStringLiteral("url"), QStringLiteral("https://console.example/")},
                          {QStringLiteral("mobile"), true},
                          {QStringLiteral("browserOnly"), true}}));

    // An item that has it starts checked; unchecking removes the key.
    Item inBrowser = page;
    inBrowser.config.insert(QStringLiteral("browserOnly"), true);
    ItemDialog edit(inBrowser, kinds, false);
    auto *editBox = edit.findChild<QAbstractButton *>(QStringLiteral("browserOnly"));
    QVERIFY(editBox->isChecked());
    QCOMPARE(edit.value(), inBrowser);
    editBox->setChecked(false);
    QCOMPARE(edit.value().config, page.config);

    // Kinds that cannot open only in the browser have no box.
    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false);
    QVERIFY(!noteDialog.findChild<QAbstractButton *>(QStringLiteral("browserOnly")));
}

// The Reload row sets config.refresh in seconds, shows whole minutes in
// minutes, and removes the key when off. Kinds without it have no row.
void TestDialogs::itemAutoRefresh()
{
    Item page;
    page.id = QStringLiteral("i-1");
    page.kind = QStringLiteral("page");
    page.title = QStringLiteral("Status");
    page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://status.example/")}};

    ItemDialog dialog(page, kinds, false);
    QVERIFY(dialog.hasAutoRefresh());
    auto *box = dialog.findChild<QAbstractButton *>(QStringLiteral("autoRefresh"));
    auto *count = dialog.findChild<QSpinBox *>(QStringLiteral("autoRefreshCount"));
    auto *unit = dialog.findChild<QComboBox *>(QStringLiteral("autoRefreshUnit"));
    QVERIFY(box && count && unit);
    QVERIFY(!box->isChecked());
    QVERIFY(!count->isEnabled());
    QCOMPARE(count->value(), 5);
    QCOMPARE(unit->currentData().toInt(), 60);
    QCOMPARE(dialog.value(), page);

    // Checking it takes the number and unit shown: 5 minutes.
    box->setChecked(true);
    QVERIFY(count->isEnabled());
    QCOMPARE(dialog.value().config.value(QStringLiteral("refresh")).toInt(), 300);
    unit->setCurrentIndex(0);
    count->setValue(30);
    QCOMPARE(dialog.value().config,
             (QJsonObject{{QStringLiteral("url"), QStringLiteral("https://status.example/")},
                          {QStringLiteral("refresh"), 30}}));

    // Seconds that are not whole minutes show in seconds; up to a day fits.
    Item every = page;
    every.config.insert(QStringLiteral("refresh"), 90);
    ItemDialog edit(every, kinds, false);
    QVERIFY(edit.findChild<QAbstractButton *>(QStringLiteral("autoRefresh"))->isChecked());
    QCOMPARE(edit.findChild<QSpinBox *>(QStringLiteral("autoRefreshCount"))->value(), 90);
    QCOMPARE(edit.findChild<QComboBox *>(QStringLiteral("autoRefreshUnit"))->currentData().toInt(), 1);
    QCOMPARE(edit.value(), every);
    edit.setAutoRefresh(86400);
    QCOMPARE(edit.value().config.value(QStringLiteral("refresh")).toInt(), 86400);
    edit.setAutoRefresh(0);
    QCOMPARE(edit.value().config, page.config);

    // Kinds without it have no row.
    Item note;
    note.id = QStringLiteral("i-2");
    note.kind = QStringLiteral("note");
    note.title = QStringLiteral("Notes");
    ItemDialog noteDialog(note, kinds, false);
    QVERIFY(!noteDialog.hasAutoRefresh());
    QVERIFY(!noteDialog.findChild<QSpinBox *>(QStringLiteral("autoRefreshCount")));
}

// Without both the registration and the server, there is no Extension tab.
void TestDialogs::settingsWithoutExtension()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);

    SettingsDialog none(fixture.settings);
    QVERIFY(!none.findChild<QWidget *>(QStringLiteral("extensionPage")));
    QVERIFY(none.hostStateText().isEmpty());
    QVERIFY(none.extensionStateText().isEmpty());
    none.registerHost();
    QVERIFY(!QFileInfo::exists(registration->manifestPath()));

    SettingsDialog onlyRegistration(fixture.settings, nullptr, registration.get(), nullptr);
    QVERIFY(!onlyRegistration.findChild<QWidget *>(QStringLiteral("extensionPage")));
    SettingsDialog onlyServer(fixture.settings, nullptr, nullptr, &server);
    QVERIFY(!onlyServer.findChild<QWidget *>(QStringLiteral("extensionPage")));

    SettingsDialog both(fixture.settings, nullptr, registration.get(), &server);
    QVERIFY(both.findChild<QWidget *>(QStringLiteral("extensionPage")));
}

void TestDialogs::settingsHostStates()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));

    // No host next to the app.
    {
        const auto registration = fixture.registration(fixture.hostPath());
        SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
        QCOMPARE(dialog.hostStateText(), QStringLiteral("The helper program mirantepages-host is missing"));
        QVERIFY(!extensionButton(dialog, QStringLiteral("registerHost"))->isEnabled());
        QVERIFY(!extensionButton(dialog, QStringLiteral("unregisterHost"))->isEnabled());
    }

    QVERIFY(fixture.makeHost());
    const auto registration = fixture.registration(fixture.hostPath());
    {
        SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
        QCOMPARE(dialog.hostStateText(), QStringLiteral("Not registered"));
        QVERIFY(extensionButton(dialog, QStringLiteral("registerHost"))->isEnabled());
        QVERIFY(!extensionButton(dialog, QStringLiteral("unregisterHost"))->isEnabled());
    }

    QVERIFY(registration->registerHost());
    {
        SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
        QCOMPARE(dialog.hostStateText(), QStringLiteral("Registered"));
        QVERIFY(!extensionButton(dialog, QStringLiteral("registerHost"))->isEnabled());
        QVERIFY(extensionButton(dialog, QStringLiteral("unregisterHost"))->isEnabled());
    }

    // Another copy of the app registered itself.
    const QString other = fixture.dir.filePath(QStringLiteral("other/mirantepages-host"));
    {
        QFile file(registration->manifestPath());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(fixture.registration(other)->manifest()).toJson());
    }
    {
        SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
        QCOMPARE(dialog.hostStateText(), QStringLiteral("Registered for another copy of Mirante Pages at %1")
                                             .arg(QDir::toNativeSeparators(other)));
        QVERIFY(extensionButton(dialog, QStringLiteral("registerHost"))->isEnabled());
        QVERIFY(extensionButton(dialog, QStringLiteral("unregisterHost"))->isEnabled());
    }
}

// Register and Unregister act at once, update the texts and buttons, and
// keep whether the registration is off.
void TestDialogs::settingsRegisterAndUnregister()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    QVERIFY(fixture.makeHost());
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));
    fixture.settings.setHostRegistrationOff(true);

    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    QPushButton *registerButton = extensionButton(dialog, QStringLiteral("registerHost"));
    QPushButton *unregisterButton = extensionButton(dialog, QStringLiteral("unregisterHost"));
    QVERIFY(registerButton);
    QVERIFY(unregisterButton);
    QCOMPARE(registerButton->text(), QStringLiteral("Register"));
    QCOMPARE(unregisterButton->text(), QStringLiteral("Unregister"));

    QTest::mouseClick(registerButton, Qt::LeftButton);
    QCOMPARE(registration->state(), platform::HostRegistration::State::Registered);
    QCOMPARE(dialog.hostStateText(), QStringLiteral("Registered"));
    QVERIFY(!fixture.settings.hostRegistrationOff());
    QVERIFY(!registerButton->isEnabled());
    QVERIFY(unregisterButton->isEnabled());
    QVERIFY(extensionLabel(dialog, QStringLiteral("hostError"))->isHidden());

    QTest::mouseClick(unregisterButton, Qt::LeftButton);
    QCOMPARE(registration->state(), platform::HostRegistration::State::NotRegistered);
    QCOMPARE(dialog.hostStateText(), QStringLiteral("Not registered"));
    QVERIFY(fixture.settings.hostRegistrationOff());
    QVERIFY(registerButton->isEnabled());
    QVERIFY(!unregisterButton->isEnabled());

    // Cancel does not undo them.
    dialog.registerHost();
    dialog.reject();
    QCOMPARE(registration->state(), platform::HostRegistration::State::Registered);
    QVERIFY(!fixture.settings.hostRegistrationOff());
}

// A failure shows its error under the buttons, and leaves the setting.
void TestDialogs::settingsRegisterFails()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    QVERIFY(fixture.makeHost());
    // A file where the manifest's folder should be.
    {
        QFile file(fixture.manifestFolder());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("file");
    }
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));
    fixture.settings.setHostRegistrationOff(true);

    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    QLabel *error = extensionLabel(dialog, QStringLiteral("hostError"));
    QVERIFY(error);
    QVERIFY(error->isHidden());
    dialog.registerHost();
    QVERIFY(!error->isHidden());
    QVERIFY(!error->text().isEmpty());
    QCOMPARE(dialog.hostStateText(), QStringLiteral("Not registered"));
    QVERIFY(fixture.settings.hostRegistrationOff());

    // The next success clears it.
    QVERIFY(QFile::remove(fixture.manifestFolder()));
    dialog.registerHost();
    QVERIFY(error->isHidden());
    QCOMPARE(dialog.hostStateText(), QStringLiteral("Registered"));
}

// A server that does not listen: not connected, another instance serves the
// extension, and this one changes no registration.
void TestDialogs::settingsNotConnected()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    QVERIFY(fixture.makeHost());
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);

    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    QCOMPARE(dialog.extensionStateText(), QStringLiteral("Not connected"));
    QVERIFY(extensionLabel(dialog, QStringLiteral("reloadExtension"))->isHidden());
    QLabel *other = extensionLabel(dialog, QStringLiteral("otherServer"));
    QVERIFY(other);
    QVERIFY(!other->isHidden());
    QCOMPARE(other->text(), QStringLiteral("Another Mirante Pages on this computer serves the extension. Register and "
                                           "Unregister in its Settings."));

    // Not registered: Register is disabled and does nothing.
    QCOMPARE(dialog.hostStateText(), QStringLiteral("Not registered"));
    QVERIFY(!extensionButton(dialog, QStringLiteral("registerHost"))->isEnabled());
    QVERIFY(!extensionButton(dialog, QStringLiteral("unregisterHost"))->isEnabled());
    dialog.registerHost();
    QCOMPARE(registration->state(), platform::HostRegistration::State::NotRegistered);

    // Registered by the other instance: Unregister is disabled and does
    // nothing either.
    QVERIFY(registration->registerHost());
    SettingsDialog registered(fixture.settings, nullptr, registration.get(), &server);
    QCOMPARE(registered.hostStateText(), QStringLiteral("Registered"));
    QVERIFY(!extensionButton(registered, QStringLiteral("registerHost"))->isEnabled());
    QVERIFY(!extensionButton(registered, QStringLiteral("unregisterHost"))->isEnabled());
    registered.unregisterHost();
    QCOMPARE(registration->state(), platform::HostRegistration::State::Registered);
    QVERIFY(!fixture.settings.hostRegistrationOff());
    QVERIFY(registration->unregisterHost());
}

void TestDialogs::settingsListening()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));

    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    QCOMPARE(dialog.extensionStateText(), QStringLiteral("Not connected"));
    QVERIFY(extensionLabel(dialog, QStringLiteral("otherServer"))->isHidden());
}

// The extension's state follows the connection, and the versions are
// compared.
void TestDialogs::settingsConnected()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    const auto registration = fixture.registration(fixture.hostPath());
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));

    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    QLabel *reload = extensionLabel(dialog, QStringLiteral("reloadExtension"));
    QVERIFY(reload);
    QCOMPARE(reload->text(), QStringLiteral("Reload the extension at chrome://extensions"));

    // An older extension.
    {
        QLocalSocket socket;
        socket.connectToServer(server.serverName());
        QVERIFY(socket.waitForConnected(2000));
        socket.write(helloLine(QStringLiteral("0.0.1")));
        QTRY_COMPARE(dialog.extensionStateText(), QStringLiteral("Connected (version 0.0.1)"));
        QVERIFY(!reload->isHidden());
        socket.disconnectFromServer();
        QTRY_COMPARE(dialog.extensionStateText(), QStringLiteral("Not connected"));
        QVERIFY(reload->isHidden());
    }

    // The same version as the app.
    {
        QLocalSocket socket;
        socket.connectToServer(server.serverName());
        QVERIFY(socket.waitForConnected(2000));
        socket.write(helloLine(QStringLiteral(MP_VERSION)));
        QTRY_COMPARE(dialog.extensionStateText(),
                     QStringLiteral("Connected (version %1)").arg(QStringLiteral(MP_VERSION)));
        QVERIFY(reload->isHidden());
    }
}

// Every wrapped text of the settings dialog has the width and height it
// needs, when the dialog opens, when it is made narrower and lower, and when
// an error with a long path appears.
void TestDialogs::settingsTextsFit()
{
    ExtensionFixture fixture;
    QVERIFY(fixture.dir.isValid());
    QVERIFY(fixture.makeHost());
    // A file where the manifest's folder should be, so Register fails. Its
    // name is one long word, as a Windows path is, whose backslashes allow
    // no line break.
    const QString folder = fixture.dir.filePath(QStringLiteral("hosts") + QString(80, QLatin1Char('x')));
    {
        QFile file(folder);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("file");
    }
    const auto registration = fixture.registration(fixture.hostPath());
    registration->setManifestFolder(folder);
    ExtensionServer server(model, fixture.settings);
    QVERIFY(server.listen(testServerName()));
    SettingsDialog dialog(fixture.settings, nullptr, registration.get(), &server);
    auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("tabs"));
    QVERIFY(tabs);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));

    const auto verifyFits = [&dialog](const char *when) {
        QCoreApplication::processEvents();
        const auto buttons = dialog.findChildren<QAbstractButton *>();
        for (QAbstractButton *button : buttons) {
            if (button->isVisible())
                QVERIFY2(button->height() >= button->minimumSizeHint().height(), when);
        }
        const auto labels = dialog.findChildren<QLabel *>();
        for (QLabel *label : labels) {
            if (!label->isVisible() || !label->wordWrap() || label->text().isEmpty())
                continue;
            // A word wider than the label would be cut off.
            QVERIFY2(label->width() >= label->minimumSizeHint().width(),
                     qPrintable(QStringLiteral("%1: %2 (width %3, needs %4)")
                                    .arg(QLatin1String(when), label->text())
                                    .arg(label->width())
                                    .arg(label->minimumSizeHint().width())));
            QVERIFY2(label->height() >= label->heightForWidth(label->width()),
                     qPrintable(QStringLiteral("%1: %2 (width %3, height %4, needs %5)")
                                    .arg(QLatin1String(when), label->text())
                                    .arg(label->width())
                                    .arg(label->height())
                                    .arg(label->heightForWidth(label->width()))));
        }
    };
    const auto verifyEveryTab = [&](const char *when) {
        for (int i = 0; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            verifyFits(when);
            if (QTest::currentTestFailed())
                return;
        }
    };
    verifyEveryTab("opened");

    dialog.resize(dialog.minimumWidth(), 50);
    verifyEveryTab("narrow");
    QVERIFY(dialog.height() > 50);

    // The error under the buttons.
    tabs->setCurrentWidget(dialog.findChild<QWidget *>(QStringLiteral("extensionPage")));
    dialog.registerHost();
    QVERIFY(!dialog.findChild<QLabel *>(QStringLiteral("hostError"))->isHidden());
    verifyFits("error");
}

namespace {

// A checked plugin made by hand, as PluginLibrary::check() gives it.
InstallCheck pluginCheck(const QString &version, InstallCheck::Action action, const QString &installed = {},
                         const QStringList &hosts = {}, const QStringList &permissions = {})
{
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->manifest.manifestVersion = 1;
    snapshot->manifest.id = QStringLiteral("notes-board");
    snapshot->manifest.name = QStringLiteral("Notes <b>board</b>");
    snapshot->manifest.entry = QStringLiteral("index.html");
    snapshot->manifest.version = *PluginVersion::parse(version);
    snapshot->manifest.updateUrl = QUrl(QStringLiteral("https://example.com/notes-board/"));
    snapshot->manifest.hosts = hosts;
    snapshot->manifest.permissions = permissions;
    InstallCheck check;
    check.snapshot = snapshot;
    check.action = action;
    if (!installed.isEmpty())
        check.installedVersion = PluginVersion::parse(installed);
    return check;
}

QPushButton *confirmButton(const QDialog &dialog) { return dialog.findChild<QPushButton *>(QStringLiteral("confirm")); }

} // namespace

void TestDialogs::pluginInstallActions()
{
    using Action = InstallCheck::Action;
    PluginInstallDialog install(pluginCheck(QStringLiteral("1.3.0"), Action::Install));
    QCOMPARE(install.actionText(), QStringLiteral("Install"));
    QVERIFY(confirmButton(install));
    QCOMPARE(confirmButton(install)->text(), QStringLiteral("Install"));
    PluginInstallDialog update(pluginCheck(QStringLiteral("1.3.0"), Action::Update, QStringLiteral("1.2.0")));
    QCOMPARE(update.actionText(), QStringLiteral("Update from 1.2.0 to 1.3.0"));
    QCOMPARE(confirmButton(update)->text(), QStringLiteral("Update from 1.2.0 to 1.3.0"));
    PluginInstallDialog reinstall(pluginCheck(QStringLiteral("1.3.0"), Action::Reinstall, QStringLiteral("1.3.0")));
    QCOMPARE(reinstall.actionText(), QStringLiteral("Reinstall 1.3.0"));
    PluginInstallDialog downgrade(pluginCheck(QStringLiteral("1.2.0"), Action::Downgrade, QStringLiteral("1.3.0")));
    QCOMPARE(downgrade.actionText(), QStringLiteral("Downgrade from 1.3.0 to 1.2.0"));

    // The texts from the file are plain text.
    auto *name = install.findChild<QLabel *>(QStringLiteral("pluginName"));
    QVERIFY(name);
    QCOMPARE(name->textFormat(), Qt::PlainText);
    QCOMPARE(name->text(), QStringLiteral("Notes <b>board</b>"));
    QCOMPARE(install.findChild<QLabel *>(QStringLiteral("pluginId"))->text(), QStringLiteral("notes-board"));
    QCOMPARE(install.findChild<QLabel *>(QStringLiteral("pluginVersion"))->text(), QStringLiteral("1.3.0"));
    QCOMPARE(install.findChild<QLabel *>(QStringLiteral("pluginUpdateUrl"))->text(),
             QStringLiteral("https://example.com/notes-board/"));
    QCOMPARE(install.hostLines(), QStringList{QStringLiteral("None")});

    install.accept();
    QCOMPARE(install.result(), int(QDialog::Accepted));
}

void TestDialogs::pluginInstallDowngradeAsks()
{
    PluginInstallDialog dialog(pluginCheck(QStringLiteral("1.2.0"), InstallCheck::Action::Downgrade,
                                           QStringLiteral("1.3.0")));
    int asked = 0;
    bool answer = false;
    dialog.setDowngradeConfirmer([&] {
        ++asked;
        return answer;
    });
    dialog.accept();
    QCOMPARE(asked, 1);
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    answer = true;
    dialog.accept();
    QCOMPARE(asked, 2);
    QCOMPARE(dialog.result(), int(QDialog::Accepted));

    // Other actions do not ask.
    PluginInstallDialog update(pluginCheck(QStringLiteral("1.3.0"), InstallCheck::Action::Update,
                                           QStringLiteral("1.2.0")));
    update.setDowngradeConfirmer([&] {
        ++asked;
        return false;
    });
    update.accept();
    QCOMPARE(asked, 2);
    QCOMPARE(update.result(), int(QDialog::Accepted));
}

void TestDialogs::pluginInstallMarksChanges()
{
    PluginInstallDialog dialog(pluginCheck(QStringLiteral("1.3.0"), InstallCheck::Action::Update,
                                           QStringLiteral("1.2.0"),
                                           {QStringLiteral("api.example.com"), QStringLiteral("cdn.example.com")},
                                           {QStringLiteral("fetch")}));
    // Without the installed snapshot, nothing is marked.
    QCOMPARE(dialog.hostLines(), (QStringList{QStringLiteral("api.example.com"), QStringLiteral("cdn.example.com")}));
    auto installed = std::make_shared<PluginSnapshot>();
    installed->manifest.id = QStringLiteral("notes-board");
    installed->manifest.version = *PluginVersion::parse(QStringLiteral("1.2.0"));
    installed->manifest.hosts = {QStringLiteral("api.example.com"), QStringLiteral("old.example.com")};
    installed->manifest.permissions = {QStringLiteral("secrets")};
    dialog.setInstalled(installed);
    QCOMPARE(dialog.hostLines(),
             (QStringList{QStringLiteral("api.example.com"), QStringLiteral("cdn.example.com (new)"),
                          QStringLiteral("old.example.com (removed)")}));
    QCOMPARE(dialog.permissionLines(),
             (QStringList{QStringLiteral("fetch (new): requests to the hosts above, made by the app"),
                          QStringLiteral("secrets (removed): values kept in this computer's key store")}));
}

void TestDialogs::pluginInstallPermissionMeanings()
{
    PluginInstallDialog dialog(pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install, {},
                                           {QStringLiteral("api.example.com")},
                                           {QStringLiteral("fetch"), QStringLiteral("secrets"),
                                            QStringLiteral("tabs"), QStringLiteral("accounts")}));
    QCOMPARE(dialog.permissionLines(),
             (QStringList{QStringLiteral("fetch: requests to the hosts above, made by the app"),
                          QStringLiteral("secrets: values kept in this computer's key store"),
                          QStringLiteral("tabs: the titles and addresses of the tabs in its tab group"),
                          QStringLiteral("accounts: your accounts for the hosts above, without seeing their tokens")}));
    PluginInstallDialog none(pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install));
    QCOMPARE(none.permissionLines(), QStringList{QStringLiteral("None")});
}

void TestDialogs::pluginInstallFetchWithoutHosts()
{
    PluginInstallDialog noHosts(
        pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install, {}, {}, {QStringLiteral("fetch")}));
    auto *line = noHosts.findChild<QLabel *>(QStringLiteral("pluginNoHosts"));
    QVERIFY(line);
    QCOMPARE(line->textFormat(), Qt::PlainText);
    QCOMPARE(line->text(), QStringLiteral("It asks for fetch but names no host, so it cannot reach any."));

    // With a host, or without fetch: no line.
    PluginInstallDialog withHost(pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install, {},
                                             {QStringLiteral("api.example.com")}, {QStringLiteral("fetch")}));
    QVERIFY(!withHost.findChild<QLabel *>(QStringLiteral("pluginNoHosts")));
    PluginInstallDialog secretsOnly(
        pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install, {}, {}, {QStringLiteral("secrets")}));
    QVERIFY(!secretsOnly.findChild<QLabel *>(QStringLiteral("pluginNoHosts")));
}

void TestDialogs::pluginInstallError()
{
    InstallCheck check = pluginCheck(QStringLiteral("1.0.0"), InstallCheck::Action::Install);
    check.error = QStringLiteral("The manifest's <i>id</i> is missing.");
    PluginInstallDialog dialog(check);
    QVERIFY(dialog.actionText().isEmpty());
    QVERIFY(!confirmButton(dialog));
    auto *error = dialog.findChild<QLabel *>(QStringLiteral("pluginError"));
    QVERIFY(error);
    QCOMPARE(error->textFormat(), Qt::PlainText);
    QCOMPARE(error->text(), check.error);
    QVERIFY(!dialog.findChild<QLabel *>(QStringLiteral("pluginName")));
    auto *buttons = dialog.findChild<QDialogButtonBox *>();
    QVERIFY(buttons);
    QVERIFY(buttons->button(QDialogButtonBox::Close));
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
}

void TestDialogs::settingsPlugins()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DeviceSettings settings(dir.filePath(QStringLiteral("settings.ini")));
    PluginLibrary library(dir.filePath(QStringLiteral("plugins.d")), settings,
                          *PluginVersion::parse(QStringLiteral("1.0.0")));

    SettingsDialog without(settings);
    QVERIFY(!without.findChild<QWidget *>(QStringLiteral("pluginsPage")));
    QVERIFY(!without.pluginsEnabled());

    SettingsDialog dialog(settings, nullptr, nullptr, nullptr, &library);
    auto *section = dialog.findChild<QWidget *>(QStringLiteral("pluginsPage"));
    QVERIFY(section);
    // Not marked Experimental since decision 0081: the tab holds only the
    // boxes.
    QVERIFY(section->findChildren<QLabel *>().isEmpty());
    auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("tabs"));
    QVERIFY(tabs);
    QCOMPARE(tabs->tabText(tabs->indexOf(section)), QStringLiteral("Plugins"));
    QCOMPARE(tabs->currentIndex(), 0);
    dialog.showPluginsTab();
    QCOMPARE(tabs->currentWidget(), section);
    QCOMPARE(section->findChild<QCheckBox *>(QStringLiteral("pluginsEnabled"))->toolTip(),
             QStringLiteral("Plugins are web pages in zip files, installed on each computer. Install only plugins "
                            "you trust."));

    // Off by default, with no Plugins… button: File > Plugins… opens the
    // dialog.
    QVERIFY(!dialog.pluginsEnabled());
    QVERIFY(!section->findChild<QPushButton *>(QStringLiteral("showPlugins")));

    // The box takes effect on OK, not before, and Cancel drops it.
    dialog.setPluginsEnabled(true);
    QVERIFY(!library.isEnabled());
    QVERIFY(!settings.pluginsEnabled());
    dialog.reject();
    QVERIFY(!library.isEnabled());
    QVERIFY(!settings.pluginsEnabled());

    SettingsDialog on(settings, nullptr, nullptr, nullptr, &library);
    QVERIFY(!on.pluginsEnabled());
    on.setPluginsEnabled(true);
    on.accept();
    QVERIFY(library.isEnabled());
    QVERIFY(settings.pluginsEnabled());

    SettingsDialog off(settings, nullptr, nullptr, nullptr, &library);
    QVERIFY(off.pluginsEnabled());
    off.setPluginsEnabled(false);
    QVERIFY(library.isEnabled());
    off.accept();
    QVERIFY(!library.isEnabled());
    QVERIFY(!settings.pluginsEnabled());

    // Plugin developer mode: off by default, enabled only while plugins are
    // checked, and handed to the library on OK (decision 0079).
    SettingsDialog developer(settings, nullptr, nullptr, nullptr, &library);
    auto *developerBox =
        developer.findChild<QWidget *>(QStringLiteral("pluginsPage"))->findChild<QCheckBox *>(
            QStringLiteral("pluginDeveloperMode"));
    QVERIFY(developerBox);
    QCOMPARE(developerBox->text(), QStringLiteral("Plugin developer mode"));
    QVERIFY(!developer.pluginDeveloperMode());
    QVERIFY(!developerBox->isEnabled());
    developer.setPluginsEnabled(true);
    QVERIFY(developerBox->isEnabled());
    developer.setPluginDeveloperMode(true);
    QVERIFY(!library.isDeveloperMode());
    developer.accept();
    QVERIFY(library.isDeveloperMode());
    QVERIFY(settings.pluginDeveloperMode());

    SettingsDialog developerOff(settings, nullptr, nullptr, nullptr, &library);
    QVERIFY(developerOff.pluginDeveloperMode());
    developerOff.setPluginDeveloperMode(false);
    developerOff.accept();
    QVERIFY(!library.isDeveloperMode());
    QVERIFY(!settings.pluginDeveloperMode());
}

QTEST_MAIN(TestDialogs)
#include "tst_dialogs.moc"
