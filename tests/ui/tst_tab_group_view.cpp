// Tests TabGroupView and ItemPlaceholder on a model built by hand, with fake
// kinds "web" and "markdown" whose views make no pages: tabs match the items
// by id, views are kept across reorders and additions, the header's tint
// follows the group colour and the palette, the view reports the tab group's
// changes and removal, a moved tab group keeps its view, items moved in and
// out gain and lose tabs, and a tab group of a trashed task closes. A tab
// group gone from every task closes on the next turn of the event loop, so a
// move that arrives source first keeps its view.
//
// Then the tabs of M3: views made again only when they should be, the +
// button and the toolbar, temporary tabs and Keep, reorder by dragging with
// the mouse, close with and without Shift, drops and paste, the tab menu,
// staged loading, undimmed icons, the view pool, and profiles cleared or
// removed.
//
// Then focus tab groups (M6): a focus view's tabs follow the visible
// references, its tint, its removal, closing, Keep, menus, drops and
// reorder, its loading outside the view pool; and in a tab group, an item
// in a focus tab group keeps its own page. tst_page_owners tests the
// handoff of pages between views.
//
// Then the kinds' choices of M7: addChoice() makes the tab current, the +
// menus list a plugin-like kind's choices, a focus view refuses them, and a
// view's own actions show in its tab's menu. And the list of tabs a plugin
// may read (decision 0105), in a tab group and in a focus tab group.
#include "../support/WebTestMain.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "core/Store.h"
#include "kinds/ItemContext.h"
#include "kinds/KindRegistry.h"
#include "ui/DestinationPicker.h"
#include "ui/EntityActions.h"
#include "ui/ItemPlaceholder.h"
#include "ui/LineIcons.h"
#include "ui/PageServices.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "web/PageUnloader.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QStyle>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <memory>

using namespace mirantepages;

namespace {

// The address of each fake page, in the order their load() made them loaded.
QStringList loadOrder;

class LightView : public ItemView {
    Q_OBJECT
public:
    explicit LightView(ItemContext &context)
        : context(context)
    {
    }
    void configChanged() override { ++configChanges; }
    // Writes the text not saved yet, as a note's view does.
    void savePending() override
    {
        if (pending.isEmpty())
            return;
        QJsonObject config = context.config();
        config.insert(QStringLiteral("text"), pending);
        pending.clear();
        context.updateConfig(config);
    }

    ItemContext &context;
    int configChanges = 0;
    QString pending;
};

// A view with a page: it loads only when asked, reports loadFinished() only
// when finish() is called, and has a toolbar.
class HeavyView : public ItemView {
    Q_OBJECT
public:
    explicit HeavyView(ItemContext &context)
        : context(context), bar(new QWidget(this)),
          url(context.config().value(QStringLiteral("url")).toString())
    {
        bar->setObjectName(QStringLiteral("heavyToolbar"));
    }
    QWidget *toolbar() const override { return bar; }
    void configChanged() override { ++configChanges; }
    bool isHeavy() const override { return true; }
    bool isLoaded() const override { return loaded; }
    void load() override
    {
        if (loaded)
            return;
        loaded = true;
        loadOrder << url.toString();
        emit loadedChanged(true);
    }
    void unload() override
    {
        if (!loaded)
            return;
        loaded = false;
        ++unloads;
        emit loadedChanged(false);
    }
    QUrl currentUrl() const override { return url; }
    QString pageTitle() const override { return title; }
    void focusAddress() override { ++focused; }
    bool isAwayFromSaved() const override { return away; }
    void backToSaved() override
    {
        away = false;
        ++backs;
    }
    void reload() override { ++reloads; }
    void finish() { emit loadFinished(); }

    ItemContext &context;
    QWidget *bar;
    QUrl url;
    QString title;
    bool away = false;
    int backs = 0;
    int reloads = 0;
    bool loaded = false;
    int unloads = 0;
    int focused = 0;
    int configChanges = 0;
};

class FakeWebKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("web"); }
    QString name() const override { return QStringLiteral("Web page"); }
    QString iconName() const override { return QStringLiteral("page"); }
    QString address(const QJsonObject &config) const override
    {
        return config.value(QStringLiteral("url")).toString();
    }
    bool acceptsUrl(const QUrl &url) const override
    {
        return url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http");
    }
    QJsonObject configFromUrl(const QUrl &url) const override { return {{QStringLiteral("url"), url.toString()}}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &config) const override { return QUrl(address(config)).host(); }
    bool usesProfile() const override { return true; }
    bool hasMobileVersion() const override { return true; }
    bool hasNewerChrome() const override { return true; }
    bool hasBrowserOnly() const override { return true; }
    bool hasZoom() const override { return true; }
    QStringList viewKeys() const override
    {
        return {QStringLiteral("url"), QStringLiteral("zoom"), QStringLiteral("mobile"), QStringLiteral("newerChrome")};
    }
    // As the web kind: an item that opens only in the browser gets a light
    // view.
    ItemView *createView(ItemContext &context) const override
    {
        if (!context.isTemporary() && opensOnlyInBrowser(context.config()))
            return new LightView(context);
        return new HeavyView(context);
    }
};

class FakeNoteKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("markdown"); }
    QString name() const override { return QStringLiteral("Markdown"); }
    QString iconName() const override { return QStringLiteral("note"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Notes"); }
    QStringList viewKeys() const override { return {QStringLiteral("text")}; }
    ItemView *createView(ItemContext &context) const override { return new LightView(context); }
};

// A plugin page's view: its tab menu gains Inspect.
class PluginLikeView : public ItemView {
    Q_OBJECT
public:
    explicit PluginLikeView(ItemContext &context)
        : context(context)
    {
    }
    void tabListChanged() override { ++tabListChanges; }
    ItemContext &context;
    int tabListChanges = 0;
    void fillTabMenu(QMenu *menu) override { menu->addAction(QStringLiteral("Inspect"), this, [this] { ++inspected; }); }
    int inspected = 0;
};

// A kind like the plugin kind: one choice per "running plugin" while
// offered is set, none otherwise, so the other tests' menus stay as they are.
class FakePluginKind : public ItemKind {
public:
    static inline bool offered = false;

    QString id() const override { return QStringLiteral("plugin"); }
    QString name() const override { return QStringLiteral("Plugin"); }
    QString iconName() const override { return QStringLiteral("plugin"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &config) const override
    {
        return config.value(QStringLiteral("plugin")).toString();
    }
    std::vector<NewItemChoice> newItemChoices() const override
    {
        if (!offered)
            return {};
        return {clockChoice()};
    }
    ItemView *createView(ItemContext &context) const override { return new PluginLikeView(context); }

    static NewItemChoice clockChoice()
    {
        return NewItemChoice{QStringLiteral("plugin"), QStringLiteral("Clock"), QIcon(),
                             QJsonObject{{QStringLiteral("plugin"), QStringLiteral("clock")}}, QStringLiteral("Clock")};
    }
};

HeavyView *heavy(ItemView *view) { return qobject_cast<HeavyView *>(view); }

const QString groupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString projectId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString tabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString otherTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString webId = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString noteId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString pdfId = QStringLiteral("e0000000-0000-4000-8000-000000000003");
const QString newId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
const QString farItemId = QStringLiteral("e0000000-0000-4000-8000-000000000005");
// A second task in the same project, and a group with a project and a task.
const QString siblingTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString homeGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString homeProjectId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString homeTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString farTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString trashedAt = QStringLiteral("2026-12-07T10:00:00Z");
// Focus tab groups, an Inbox entry, and an id of no item.
const QString focusId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString otherFocusId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString inboxEntryId = QStringLiteral("10000000-0000-4000-8000-000000000001");
const QString inboxItemId = QStringLiteral("e0000000-0000-4000-8000-000000000006");
const QString missingId = QStringLiteral("e0000000-0000-4000-8000-000000000099");

Item makeItem(const QString &id, const QString &kind, const QString &title, const QJsonObject &config = {})
{
    Item item;
    item.id = id;
    item.kind = kind;
    item.title = title;
    item.config = config;
    return item;
}

QJsonObject urlConfig(const QString &url) { return {{QStringLiteral("url"), url}}; }

FocusGroup focusGroup(const QString &id, const QStringList &items)
{
    FocusGroup group;
    group.id = id;
    group.name = QStringLiteral("Focus work");
    group.colour = QStringLiteral("blue");
    group.items = items;
    return group;
}

// An Inbox entry with a web page.
InboxEntry inboxEntry()
{
    InboxEntry entry;
    entry.id = inboxEntryId;
    entry.item = makeItem(inboxItemId, QStringLiteral("web"), QStringLiteral("Inbox page"),
                          urlConfig(QStringLiteral("https://inbox.example.com/")));
    return entry;
}

Group group(const QString &colour)
{
    Group group;
    group.id = groupId;
    group.name = QStringLiteral("Work");
    group.colour = colour;
    return group;
}

TabGroup tabGroup()
{
    TabGroup tabGroup;
    tabGroup.id = tabGroupId;
    tabGroup.name = QStringLiteral("Review MR 13500");
    tabGroup.colour = QStringLiteral("blue");
    tabGroup.items = {
        makeItem(webId, QStringLiteral("web"), QStringLiteral("MR !13500"), urlConfig(QStringLiteral("https://gitlab.com/mr/13500"))),
        makeItem(noteId, QStringLiteral("markdown"), QStringLiteral("Notes"),
                 {{QStringLiteral("text"), QStringLiteral("# Notes")}}),
        makeItem(pdfId, QStringLiteral("pdf"), QStringLiteral("Spec"),
                 {{QStringLiteral("path"), QStringLiteral("files/spec.pdf")}}),
    };
    return tabGroup;
}

// The id of the n-th page of pagesTabGroup(), from 1.
QString pageId(int n) { return QStringLiteral("e1000000-0000-4000-8000-00000000000%1").arg(n); }
QString pageUrl(int n) { return QStringLiteral("https://example.com/%1").arg(n); }

// A tab group of count web pages.
TabGroup pagesTabGroup(int count)
{
    TabGroup tabGroup;
    tabGroup.id = tabGroupId;
    tabGroup.name = QStringLiteral("Pages");
    for (int n = 1; n <= count; ++n)
        tabGroup.items.push_back(makeItem(pageId(n), QStringLiteral("web"), QStringLiteral("Page %1").arg(n),
                                          urlConfig(pageUrl(n))));
    return tabGroup;
}

Task task(std::vector<TabGroup> tabGroups)
{
    Task task;
    task.id = taskId;
    task.projectId = projectId;
    task.title = QStringLiteral("Release 2.4");
    task.tabGroups = std::move(tabGroups);
    return task;
}

ModelData modelData(const TabGroup &first = tabGroup())
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.groups = {group(QStringLiteral("#3366cc"))};
    Project project;
    project.id = projectId;
    project.groupId = groupId;
    project.name = QStringLiteral("Backend");
    data.projects = {project};
    TabGroup other;
    other.id = otherTabGroupId;
    other.name = QStringLiteral("Release notes");
    data.tasks = {task({first, other})};
    return data;
}

// Adds a sibling task, and a green group Home with a project and a task that
// holds one tab group with one web page.
void addOtherPlaces(Model &model)
{
    Task sibling;
    sibling.id = siblingTaskId;
    sibling.projectId = projectId;
    sibling.title = QStringLiteral("Release 2.5");
    sibling.order = 1;
    model.setTask(sibling);

    Group home;
    home.id = homeGroupId;
    home.name = QStringLiteral("Home");
    home.colour = QStringLiteral("#22c55e");
    home.order = 1;
    model.setGroup(home);
    Project project;
    project.id = homeProjectId;
    project.groupId = homeGroupId;
    project.name = QStringLiteral("House");
    model.setProject(project);
    TabGroup far;
    far.id = farTabGroupId;
    far.name = QStringLiteral("Shopping");
    far.items = {makeItem(farItemId, QStringLiteral("web"), QStringLiteral("Lamps"),
                          urlConfig(QStringLiteral("https://shop.example.com/lamps")))};
    Task task;
    task.id = homeTaskId;
    task.projectId = homeProjectId;
    task.title = QStringLiteral("New lamp");
    task.tabGroups = {far};
    model.setTask(task);
}

QStringList tabItems(const TabStrip *strip)
{
    QStringList ids;
    for (int i = 0; i < strip->count(); ++i)
        ids << strip->itemAt(i);
    return ids;
}

// The ids a focus tab group names, in order.
QStringList focusIds(const Model &model, const QString &focusGroupId)
{
    const FocusGroup *group = model.focusGroup(focusGroupId);
    return group ? group->items : QStringList();
}

QStringList itemIds(const TabGroup *tabGroup)
{
    QStringList ids;
    if (tabGroup) {
        for (const Item &item : tabGroup->items)
            ids << item.id;
    }
    return ids;
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

// Writes every file of the model into dir, as a workspace.
bool writeWorkspace(const QString &dir, const Model &model)
{
    for (const auto &[relPath, json] : store::serialise(model)) {
        if (!writeFile(QDir(dir).filePath(relPath), store::toBytes(json)))
            return false;
    }
    return true;
}

bool hasProblem(const Store &store, const QString &file)
{
    for (const LoadProblem &problem : store.problems()) {
        if (problem.file == file)
            return true;
    }
    return false;
}

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
    palette.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Base, QColor(0x28, 0x28, 0x28));
    palette.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Button, QColor(0x32, 0x32, 0x32));
    palette.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xd0));
    palette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    return palette;
}

QString labelText(const QWidget *view, const QString &name)
{
    const auto *label = view->findChild<QLabel *>(name);
    return label ? label->text() : QStringLiteral("<no label %1>").arg(name);
}

QColor expectedHeader(const QColor &colour)
{
    return tints::mix(QApplication::palette().color(QPalette::Window), colour, tints::itemStripStrength);
}

QStackedWidget *viewStack(const TabGroupView &view) { return view.findChild<QStackedWidget *>(QStringLiteral("views")); }

// The Keep button of a temporary tab, on the side opposite the close button.
QWidget *keepButton(const TabStrip *strip, int index)
{
    for (QTabBar::ButtonPosition side : {QTabBar::LeftSide, QTabBar::RightSide}) {
        QWidget *button = strip->tabButton(index, side);
        if (button && button->objectName() == QStringLiteral("keepButton"))
            return button;
    }
    return nullptr;
}

QImage imageOf(const QTabBar *strip, const QIcon &icon)
{
    return icon.pixmap(strip->iconSize(), 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
}

QIcon redIcon()
{
    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::red);
    return QIcon(pixmap);
}

// Opens the tab menu of index, reads its entries ("-" for a separator,
// "(text)" for a disabled entry, "text ✓" for a checked one), triggers the entry named trigger if any,
// and closes it.
QStringList menuTexts(TabGroupView &view, int index, const QString &trigger = {})
{
    QStringList texts;
    QTimer::singleShot(0, &view, [&view, &texts, trigger] {
        auto *menu = view.findChild<QMenu *>(QStringLiteral("tabMenu"));
        if (!menu)
            return;
        QAction *chosen = nullptr;
        for (QAction *action : menu->actions()) {
            if (action->isSeparator()) {
                texts << QStringLiteral("-");
                continue;
            }
            const QString text = action->isChecked() ? action->text() + QStringLiteral(" ✓") : action->text();
            texts << (action->isEnabled() ? text : QStringLiteral("(%1)").arg(text));
            if (action->text() == trigger)
                chosen = action;
        }
        menu->close();
        if (chosen)
            chosen->trigger();
    });
    emit view.strip()->menuRequested(index, QPoint(10, 10));
    return texts;
}

void sendMouse(QWidget *widget, QEvent::Type type, const QPoint &pos, Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, QPointF(pos), QPointF(widget->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(widget, &event);
}

// Drags the tab at from with the mouse, two pixels at a time as a hand does,
// until QTabBar has moved it to index to, and lets it go there. QTabBar
// moves the tabs along the way, one tab passed at a time.
void dragTab(TabStrip *strip, int from, int to)
{
    const QString id = strip->itemAt(from);
    const QPoint start = strip->tabRect(from).center();
    const QPoint step(to > from ? 2 : -2, 0);
    QPoint pos = start;
    sendMouse(strip, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
    for (int i = 0; i < 1000 && strip->indexOfItem(id) != to; ++i) {
        pos += step;
        sendMouse(strip, QEvent::MouseMove, pos, Qt::NoButton, Qt::LeftButton);
    }
    sendMouse(strip, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
}

// Two profiles, work the default and home, with the web page in home.
ModelData profilesData()
{
    ModelData data = modelData();
    Profile work;
    work.id = QStringLiteral("work");
    work.name = QStringLiteral("Work");
    Profile home;
    home.id = QStringLiteral("home");
    home.name = QStringLiteral("Home");
    data.workspace.profiles = {work, home};
    data.workspace.defaultProfile = work.id;
    data.tasks.front().tabGroups.front().items.front().profile = home.id;
    return data;
}

} // namespace

class TestTabGroupView : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;
    QPalette originalPalette;
    QTemporaryDir dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    std::unique_ptr<PageServices> services;
    QStringList questions;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;

    // Services with a view pool, an opener or a profile manager.
    PageServices servicesWith(const WebServices &web) { return PageServices{model, kinds, *actions, *settings, web}; }

private slots:
    void initTestCase()
    {
        kinds.add(std::make_unique<FakeWebKind>());
        kinds.add(std::make_unique<FakeNoteKind>());
        kinds.add(std::make_unique<FakePluginKind>());
        originalPalette = QApplication::palette();
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        actions->setConfirm([this](const QString &question) {
            questions << question;
            return true;
        });
        actions->setModifiers([this] { return modifiers; });
        actions->setInform([](const QString &) {});
        services = std::make_unique<PageServices>(PageServices{model, kinds, *actions, *settings, {}});
    }

    void init()
    {
        FakePluginKind::offered = false;
        model.reset(modelData());
        questions.clear();
        modifiers = Qt::NoModifier;
        loadOrder.clear();
    }

    void cleanup() { QApplication::setPalette(originalPalette); }

    void tabsMatchItemsInOrder()
    {
        TabGroupView view(*services, tabGroupId);
        QCOMPARE(view.tabGroupId(), tabGroupId);
        TabStrip *strip = view.strip();
        QVERIFY(strip);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(strip->tabText(0), QStringLiteral("MR !13500"));
        QCOMPARE(strip->tabText(1), QStringLiteral("Notes"));
        QCOMPARE(strip->tabText(2), QStringLiteral("Spec"));
        for (int i = 0; i < strip->count(); ++i)
            QVERIFY2(!strip->tabIcon(i).isNull(), qPrintable(QString::number(i)));
        QCOMPARE(strip->indexOfItem(noteId), 1);
        QCOMPARE(strip->indexOfItem(QStringLiteral("nope")), -1);
        QCOMPARE(strip->indexOfItem(QString()), -1);
        QVERIFY(!strip->tabsClosable());
        QVERIFY(strip->isMovable());
        QCOMPARE(view.temporaryCount(), 0);
    }

    void viewsComeFromKinds()
    {
        TabGroupView view(*services, tabGroupId);
        QStackedWidget *stack = viewStack(view);
        QVERIFY(stack);
        QCOMPARE(stack->count(), 3);
        QVERIFY(heavy(view.viewOf(webId)));
        QVERIFY(qobject_cast<LightView *>(view.viewOf(noteId)));
        // A kind this build does not know gets a placeholder.
        QVERIFY(qobject_cast<ItemPlaceholder *>(view.viewOf(pdfId)));
        for (const QString &id : {webId, noteId, pdfId})
            QVERIFY(stack->indexOf(view.viewOf(id)) >= 0);
        QCOMPARE(view.viewOf(QStringLiteral("nope")), nullptr);
        QCOMPARE(view.currentView(), view.viewOf(webId));
        // Each view's context reads its item.
        QCOMPARE(heavy(view.viewOf(webId))->context.itemId(), webId);
        QVERIFY(!heavy(view.viewOf(webId))->context.isTemporary());
        QCOMPARE(heavy(view.viewOf(webId))->url, QUrl(QStringLiteral("https://gitlab.com/mr/13500")));
        // Heavy views start unloaded.
        QVERIFY(!heavy(view.viewOf(webId))->loaded);
    }

    void placeholderText()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *pdf = view.viewOf(pdfId);
        QCOMPARE(labelText(pdf, QStringLiteral("title")), QStringLiteral("Spec"));
        QCOMPARE(labelText(pdf, QStringLiteral("kind")),
                 QStringLiteral("This item is of the kind 'pdf', which this version of Mirante Pages cannot show."));
        QVERIFY(pdf->findChild<QLabel *>(QStringLiteral("address"))->isHidden());
        // The item keeps its kind and config.
        QCOMPARE(model.item(pdfId)->kind, QStringLiteral("pdf"));
        QCOMPARE(model.item(pdfId)->config.value(QStringLiteral("path")).toString(), QStringLiteral("files/spec.pdf"));

        // A placeholder made for a known kind shows its name and address.
        Item web = *model.item(webId);
        ItemPlaceholder placeholder(web, kinds.find(QStringLiteral("web")));
        QCOMPARE(labelText(&placeholder, QStringLiteral("kind")), QStringLiteral("Web page"));
        QCOMPARE(labelText(&placeholder, QStringLiteral("address")), QStringLiteral("https://gitlab.com/mr/13500"));
    }

    void currentItem()
    {
        TabGroupView view(*services, tabGroupId);
        QCOMPARE(view.currentItemId(), webId);
        QStackedWidget *stack = viewStack(view);
        QCOMPARE(stack->currentWidget(), view.viewOf(webId));

        QSignalSpy spy(&view, &TabGroupView::currentItemChanged);
        view.setCurrentItem(pdfId);
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(view.strip()->currentIndex(), 2);
        QCOMPARE(stack->currentWidget(), view.viewOf(pdfId));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), pdfId);

        // An unknown item changes nothing.
        view.setCurrentItem(QStringLiteral("nope"));
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(spy.count(), 1);

        // A click on a tab makes its item current.
        view.strip()->setCurrentIndex(1);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(stack->currentWidget(), view.viewOf(noteId));
        QCOMPARE(spy.count(), 2);
    }

    void selectByKeys()
    {
        TabGroupView view(*services, tabGroupId);
        view.selectNext();
        QCOMPARE(view.currentItemId(), noteId);
        view.selectNext();
        view.selectNext();
        QCOMPARE(view.currentItemId(), webId);   // wraps
        view.selectPrevious();
        QCOMPARE(view.currentItemId(), pdfId);
        view.selectIndex(1);
        QCOMPARE(view.currentItemId(), noteId);
        view.selectIndex(-1);
        QCOMPARE(view.currentItemId(), pdfId);
        view.selectIndex(7);   // no such tab
        QCOMPARE(view.currentItemId(), pdfId);
    }

    void reorderKeepsViews()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QWidget *pdf = view.viewOf(pdfId);

        TabGroup changed = tabGroup();
        std::reverse(changed.items.begin(), changed.items.end());
        model.setTabGroup(taskId, changed);

        QCOMPARE(tabItems(view.strip()), (QStringList{pdfId, noteId, webId}));
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Spec"));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.viewOf(pdfId), pdf);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(view.strip()->currentIndex(), 1);
    }

    void newItemKeepsViews()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QWidget *pdf = view.viewOf(pdfId);

        model.setItem(tabGroupId, makeItem(newId, QStringLiteral("web"), QStringLiteral("Jira SW-1234"),
                                           urlConfig(QStringLiteral("https://jira.example.com"))));

        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId, newId}));
        QCOMPARE(view.strip()->tabText(3), QStringLiteral("Jira SW-1234"));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.viewOf(pdfId), pdf);
        QVERIFY(view.viewOf(newId));
        QCOMPARE(viewStack(view)->count(), 4);
        QCOMPARE(view.currentItemId(), webId);
    }

    void renamedItemUpdatesTab()
    {
        TabGroupView view(*services, tabGroupId);
        auto *note = qobject_cast<LightView *>(view.viewOf(noteId));
        Item item = *model.item(noteId);
        item.title = QStringLiteral("Meeting notes");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(1), QStringLiteral("Meeting notes"));
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(note->configChanges, 0);

        QWidget *pdf = view.viewOf(pdfId);
        Item spec = *model.item(pdfId);
        spec.title = QStringLiteral("Spec v2");
        model.setItem(tabGroupId, spec);
        QCOMPARE(view.strip()->tabText(2), QStringLiteral("Spec v2"));
        QCOMPARE(view.viewOf(pdfId), pdf);
        QCOMPARE(labelText(pdf, QStringLiteral("title")), QStringLiteral("Spec v2"));
    }

    void removedItemDropsView()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QPointer<QWidget> note = view.viewOf(noteId);
        QWidget *web = view.viewOf(webId);
        QSignalSpy spy(&view, &TabGroupView::currentItemChanged);

        TabGroup changed = tabGroup();
        changed.items.erase(changed.items.begin() + 1);
        model.setTabGroup(taskId, changed);

        QCOMPARE(tabItems(view.strip()), (QStringList{webId, pdfId}));
        QCOMPARE(view.viewOf(noteId), nullptr);
        QVERIFY(note.isNull());
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(viewStack(view)->count(), 2);
        // The current item was removed, so another one is current.
        QVERIFY(!view.currentItemId().isEmpty());
        QVERIFY(view.currentItemId() != noteId);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(viewStack(view)->currentWidget(), view.viewOf(view.currentItemId()));
    }

    void otherTaskChangesAreIgnored()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        Task other;
        other.id = QStringLiteral("c0000000-0000-4000-8000-000000000002");
        other.projectId = projectId;
        other.title = QStringLiteral("Other");
        model.setTask(other);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(view.strip()->count(), 3);
    }

    void headerTint()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *header = view.header();
        QVERIFY(header);
        QVERIFY(view.strip()->parentWidget() == header);
        QVERIFY(header->autoFillBackground());
        QCOMPARE(header->palette().color(QPalette::Window), expectedHeader(QColor(QStringLiteral("#3366cc"))));
    }

    void headerFollowsGroupColour()
    {
        TabGroupView view(*services, tabGroupId);
        model.setGroup(group(QStringLiteral("#22c55e")));
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));
    }

    void headerFollowsDarkPalette()
    {
        // Qt sends the palette change to child widgets; the window holds the
        // view as one.
        QWidget window;
        TabGroupView &view = *new TabGroupView(*services, tabGroupId, TabGroupView::Source::TabGroup, &window);
        const QColor light = view.header()->palette().color(QPalette::Window);
        // Qt 6.10 delivers the change from the event loop.
        QApplication::setPalette(darkPalette());
        const QColor dark = tints::mix(QColor(0x1e, 0x1e, 0x1e), QColor(QStringLiteral("#3366cc")),
                                       tints::itemStripStrength);
        QTRY_COMPARE(view.header()->palette().color(QPalette::Window), dark);
        QVERIFY(dark != light);
    }

    void tabGroupChanged()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupChanged);

        // An item's change is not the tab group's.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Renamed page");
        model.setItem(tabGroupId, item);
        QCOMPARE(spy.count(), 0);

        TabGroup renamed = *model.tabGroup(tabGroupId);
        renamed.name = QStringLiteral("Review MR 13501");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 1);

        renamed.colour = QStringLiteral("red");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 2);

        // The names above it are in the top tab's tooltip.
        Group work = *model.group(groupId);
        work.name = QStringLiteral("Office");
        model.setGroup(work);
        QCOMPARE(spy.count(), 3);
    }

    void removedWithItsTask()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.removeTask(taskId);
        // Checked again on the next turn of the event loop.
        QCOMPARE(spy.count(), 0);
        QTRY_COMPARE(spy.count(), 1);
        // Later changes do not report it again.
        model.reset(modelData());
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
    }

    void removedFromItsTask()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Task changed = *model.task(taskId);
        changed.tabGroups.erase(changed.tabGroups.begin());
        model.setTask(changed);
        QTRY_COMPARE(spy.count(), 1);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
    }

    void removedWithItsGroup()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.removeGroup(groupId);
        QTRY_COMPARE(spy.count(), 1);
    }

    // A move made elsewhere reloads two task files, the source first: the
    // tab group is gone from every task until the destination arrives.
    void movedSourceFirstKeepsView()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        QSignalSpy current(&view, &TabGroupView::currentItemChanged);

        Task source = *model.task(taskId);
        const TabGroup moved = source.tabGroups.front();
        source.tabGroups.erase(source.tabGroups.begin());
        Task destination = *model.task(homeTaskId);
        destination.tabGroups.push_back(moved);
        model.setTask(source);
        model.setTask(destination);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();

        QCOMPARE(removed.count(), 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(current.count(), 0);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));

        // The new task's changes reach it; a later removal still closes it.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Moved page");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Moved page"));
        model.removeTask(homeTaskId);
        QTRY_COMPARE(removed.count(), 1);
    }

    void movedToTaskOfOtherGroupKeepsView()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);

        model.moveTabGroup(tabGroupId, homeTaskId, -1);

        QCOMPARE(removed.count(), 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.currentItemId(), noteId);
        // The names above it changed, and the tint is the new group's.
        QCOMPARE(changed.count(), 1);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));

        // The new task's changes reach it; the old task's no longer do.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Moved page");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Moved page"));
        Task old = *model.task(taskId);
        old.title = QStringLiteral("Release 2.4.1");
        model.setTask(old);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(removed.count(), 0);
        model.removeTask(taskId);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(view.strip()->count(), 3);
    }

    void movedInItsGroupKeepsTint()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        const QColor tint = view.header()->palette().color(QPalette::Window);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        model.moveTabGroup(tabGroupId, siblingTaskId, 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(changed.count(), 1);   // the task's title is in the tooltip
        QCOMPARE(view.header()->palette().color(QPalette::Window), tint);
        QCOMPARE(view.strip()->count(), 3);
    }

    void projectMovedToOtherGroupRetints()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        Project project = *model.project(projectId);
        project.groupId = homeGroupId;
        model.setProject(project);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));
    }

    void itemsMovedOutAndIn()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);

        // To the other tab group of the task.
        model.moveItem(noteId, otherTabGroupId, -1);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, pdfId}));
        QCOMPARE(view.viewOf(noteId), nullptr);

        // Back, first.
        model.moveItem(noteId, tabGroupId, 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, pdfId}));
        QVERIFY(view.viewOf(noteId));

        // From a task of another group, and back there.
        model.moveItem(farItemId, tabGroupId, 2);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, farItemId, pdfId}));
        QCOMPARE(view.strip()->tabText(2), QStringLiteral("Lamps"));
        model.moveItem(farItemId, farTabGroupId, -1);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(viewStack(view)->count(), 3);
    }

    void removedCurrentSelectsNextElsePrevious()
    {
        TabGroupView view(*services, tabGroupId);
        QStackedWidget *stack = viewStack(view);

        view.setCurrentItem(noteId);
        model.removeItem(noteId);
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(stack->currentWidget(), view.viewOf(pdfId));

        // The last tab: the one before it.
        model.removeItem(pdfId);
        QCOMPARE(view.currentItemId(), webId);
        QCOMPARE(stack->currentWidget(), view.viewOf(webId));

        // The only tab: none.
        model.removeItem(webId);
        QCOMPARE(view.strip()->count(), 0);
        QCOMPARE(view.currentItemId(), QString());
    }

    void removedCurrentSkipsRemovedNeighbours()
    {
        TabGroupView view(*services, tabGroupId);
        // The current and the next go at once: the first left after them.
        view.setCurrentItem(webId);
        TabGroup changed = tabGroup();
        changed.items.erase(changed.items.begin(), changed.items.begin() + 2);
        model.setTabGroup(taskId, changed);
        QCOMPARE(view.currentItemId(), pdfId);

        // The current and the one before it go, with none after: the one
        // before them.
        model.reset(modelData());
        view.setCurrentItem(pdfId);
        changed = tabGroup();
        changed.items.erase(changed.items.begin() + 1, changed.items.end());
        model.setTabGroup(taskId, changed);
        QCOMPARE(view.currentItemId(), webId);
    }

    void removedWhenTaskTrashed()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Task task = *model.task(taskId);
        task.trashedAt = trashedAt;
        model.setTask(task);
        QCOMPARE(spy.count(), 1);
        // The tab group is still in the model; only its view closes.
        QVERIFY(model.tabGroup(tabGroupId));
    }

    void removedWhenProjectTrashed()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Project project = *model.project(projectId);
        project.trashedAt = trashedAt;
        model.setProject(project);
        QCOMPARE(spy.count(), 1);
    }

    void removedWhenMovedToTrashedTask()
    {
        addOtherPlaces(model);
        Task sibling = *model.task(siblingTaskId);
        sibling.trashedAt = trashedAt;
        model.setTask(sibling);
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.moveTabGroup(tabGroupId, siblingTaskId, -1);
        QCOMPARE(spy.count(), 1);
    }

    // Inside the constructor no one hears the signal yet, so it comes later.
    void removedWhenTrashedBeforeItOpens()
    {
        Task task = *model.task(taskId);
        task.trashedAt = trashedAt;
        model.setTask(task);
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        QCOMPARE(spy.count(), 0);
        QTRY_COMPARE(spy.count(), 1);
    }

    void removedByReset()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        ModelData data = modelData();
        data.tasks.front().tabGroups.erase(data.tasks.front().tabGroups.begin());
        model.reset(data);
        QTRY_COMPARE(spy.count(), 1);
    }

    void keptByReset()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.reset(modelData());
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(view.viewOf(webId), web);
    }

    // Views made again.

    void viewKeysReachTheView()
    {
        TabGroupView view(*services, tabGroupId);
        HeavyView *web = heavy(view.viewOf(webId));
        auto *note = qobject_cast<LightView *>(view.viewOf(noteId));

        Item item = *model.item(webId);
        item.config.insert(QStringLiteral("url"), QStringLiteral("https://gitlab.com/mr/13501"));
        item.config.insert(QStringLiteral("zoom"), 1.25);
        model.setItem(tabGroupId, item);
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(web->configChanges, 1);

        // A change of the title only is no config change.
        item.title = QStringLiteral("Renamed");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(web->configChanges, 1);

        Item text = *model.item(noteId);
        text.config.insert(QStringLiteral("text"), QStringLiteral("# Changed"));
        model.setItem(tabGroupId, text);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(note->configChanges, 1);
    }

    void otherKeysMakeTheViewAgain()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QStackedWidget *stack = viewStack(view);
        QPointer<ItemView> web = view.viewOf(webId);

        Item item = *model.item(webId);
        item.config.insert(QStringLiteral("mode"), QStringLiteral("reader"));
        model.setItem(tabGroupId, item);
        ItemView *again = view.viewOf(webId);
        QVERIFY(again);
        QVERIFY(again != web);
        QCOMPARE(stack->indexOf(again), 0);
        QCOMPARE(stack->count(), 3);
        QCOMPARE(heavy(again)->configChanges, 0);
        QTRY_VERIFY(web.isNull());

        // The current view's kind changes: made again, and still current.
        QPointer<ItemView> note = view.viewOf(noteId);
        Item changed = *model.item(noteId);
        changed.kind = QStringLiteral("web");
        changed.config = urlConfig(QStringLiteral("https://example.com/notes"));
        model.setItem(tabGroupId, changed);
        QVERIFY(heavy(view.viewOf(noteId)));
        QCOMPARE(stack->indexOf(view.viewOf(noteId)), 1);
        QCOMPARE(stack->currentWidget(), view.viewOf(noteId));
        QCOMPARE(view.currentView(), view.viewOf(noteId));
        QCOMPARE(view.currentItemId(), noteId);
        QTRY_VERIFY(note.isNull());
    }

    void loadedViewMadeAgainLoads()
    {
        TabGroupView view(*services, tabGroupId);
        heavy(view.viewOf(webId))->load();
        Item item = *model.item(webId);
        item.config.insert(QStringLiteral("mode"), QStringLiteral("reader"));
        model.setItem(tabGroupId, item);
        QVERIFY(heavy(view.viewOf(webId))->loaded);
    }

    void profileChangeMakesTheViewAgain()
    {
        ModelData data = modelData();
        Profile work;
        work.id = QStringLiteral("work");
        work.name = QStringLiteral("Work");
        Profile home;
        home.id = QStringLiteral("home");
        home.name = QStringLiteral("Home");
        data.workspace.profiles = {work, home};
        data.workspace.defaultProfile = work.id;
        model.reset(data);
        TabGroupView view(*services, tabGroupId);
        ItemView *web = view.viewOf(webId);
        ItemView *note = view.viewOf(noteId);

        Item item = *model.item(webId);
        item.profile = home.id;
        model.setItem(tabGroupId, item);
        QCOMPARE(profiles::ofItem(model, webId), home.id);
        QVERIFY(view.viewOf(webId) != web);

        // A note uses no profile: its view stays.
        Item text = *model.item(noteId);
        text.profile = home.id;
        model.setItem(tabGroupId, text);
        QCOMPARE(view.viewOf(noteId), note);

        // The group's profile reaches the web page through the tab group.
        item.profile.clear();
        model.setItem(tabGroupId, item);
        web = view.viewOf(webId);
        Group changed = *model.group(groupId);
        changed.profile = home.id;
        model.setGroup(changed);
        QVERIFY(view.viewOf(webId) != web);
    }

    // The header.

    void plusButtonAndToolbar()
    {
        TabGroupView view(*services, tabGroupId);
        auto *add = view.header()->findChild<QToolButton *>(QStringLiteral("addButton"));
        QVERIFY(add);
        QVERIFY(add->menu());
        QStringList texts;
        for (const QAction *action : add->menu()->actions())
            texts << action->text();
        QCOMPARE(texts, (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note")}));

        auto *toolbars = view.header()->findChild<QStackedWidget *>(QStringLiteral("toolbars"));
        QVERIFY(toolbars);
        QVERIFY(!toolbars->isHidden());
        QCOMPARE(toolbars->currentWidget(), heavy(view.viewOf(webId))->bar);
        view.setCurrentItem(noteId);
        QVERIFY(toolbars->isHidden());
        view.setCurrentItem(webId);
        QVERIFY(!toolbars->isHidden());
        QCOMPARE(toolbars->currentWidget(), heavy(view.viewOf(webId))->bar);

        // A click adds a blank web page, current, with its address focused.
        add->click();
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        QCOMPARE(tabGroup->items.size(), std::size_t(4));
        const Item blank = tabGroup->items.back();
        QCOMPARE(blank.kind, QStringLiteral("web"));
        QCOMPARE(blank.title, QStringLiteral("New Page"));
        QVERIFY(blank.titleFromPage);
        QVERIFY(!blank.config.contains(QStringLiteral("url")));
        QCOMPARE(view.currentItemId(), blank.id);
        QCOMPARE(heavy(view.viewOf(blank.id))->focused, 1);
        QCOMPARE(toolbars->currentWidget(), heavy(view.viewOf(blank.id))->bar);

        // The menu adds a note.
        add->menu()->actions().at(1)->trigger();
        const Item note = model.tabGroup(tabGroupId)->items.back();
        QCOMPARE(note.kind, QStringLiteral("markdown"));
        QCOMPARE(note.title, QStringLiteral("Notes"));
        QCOMPARE(view.currentItemId(), note.id);
    }

    void toolbarGoesWithItsView()
    {
        TabGroupView view(*services, tabGroupId);
        QPointer<QWidget> bar = heavy(view.viewOf(webId))->bar;
        QVERIFY(bar);
        model.removeItem(webId);
        QVERIFY(bar.isNull());
    }

    // Temporary tabs.

    void temporaryTabsOpenAtTheEnd()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        QSignalSpy current(&view, &TabGroupView::currentItemChanged);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QCOMPARE(view.temporaryCount(), 1);
        const QString a = strip->itemAt(3);
        QVERIFY(TabStrip::isTemporaryId(a));
        QVERIFY(strip->isTemporary(3));
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, a}));
        QCOMPARE(strip->currentIndex(), 3);
        QCOMPARE(view.currentItemId(), QString());
        QCOMPARE(current.count(), 1);
        QCOMPARE(current.at(0).at(0).toString(), QString());
        QVERIFY(keepButton(strip, 3));
        QVERIFY(!keepButton(strip, 0));
        QCOMPARE(strip->tabText(3), QStringLiteral("https://example.com/a"));
        HeavyView *page = heavy(view.currentView());
        QVERIFY(page);
        QVERIFY(page->loaded);
        QVERIFY(page->context.isTemporary());
        QCOMPARE(page->context.config(), urlConfig(QStringLiteral("https://example.com/a")));
        QCOMPARE(view.viewOf(a), page);

        // The page's title is the tab's.
        page->context.setPageTitle(QStringLiteral("Page"));
        QCOMPARE(strip->tabText(3), QStringLiteral("Page"));
        // It changes no item.
        page->context.updateConfig(urlConfig(QStringLiteral("https://example.com/changed")));
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));

        // A second one from the same tab: after the first.
        view.setCurrentItem(webId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        const QString b = strip->itemAt(strip->currentIndex());
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, a, b}));

        // One from a temporary tab, and one from a link in an item's view
        // that is not current: at the end too.
        strip->setCurrentIndex(3);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/c")));
        const QString c = strip->itemAt(strip->currentIndex());
        auto *note = qobject_cast<LightView *>(view.viewOf(noteId));
        note->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/d")));
        const QString d = strip->itemAt(strip->currentIndex());
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, a, b, c, d}));
        QCOMPARE(view.temporaryCount(), 4);

        // The separator goes before the first temporary tab, which is wider
        // by its gap.
        for (int i = 0; i < strip->count(); ++i)
            QCOMPARE(strip->startsTemporaryTabs(i), i == 3);
        heavy(view.viewOf(b))->context.setPageTitle(QStringLiteral("Page"));
        QCOMPARE(strip->tabRect(3).width() - strip->tabRect(4).width(), TabStrip::separatorGap);
    }

    void temporaryTabsStayAfterTheItems()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        const QString a = strip->itemAt(3);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, a}));

        // The items reordered elsewhere: it stays last.
        TabGroup changed = tabGroup();
        std::reverse(changed.items.begin(), changed.items.end());
        model.setTabGroup(taskId, changed);
        QCOMPARE(tabItems(strip), (QStringList{pdfId, noteId, webId, a}));
        QCOMPARE(strip->itemAt(strip->currentIndex()), a);

        // Its opener goes, and a new item comes: it stays last.
        model.removeItem(noteId);
        QCOMPARE(tabItems(strip), (QStringList{pdfId, webId, a}));
        model.setItem(tabGroupId, makeItem(newId, QStringLiteral("web"), QStringLiteral("New"),
                                           urlConfig(QStringLiteral("https://example.com/new"))));
        QCOMPARE(tabItems(strip), (QStringList{pdfId, webId, newId, a}));
        QCOMPARE(view.temporaryCount(), 1);
        QVERIFY(strip->startsTemporaryTabs(3));

        // Kept, it goes right of the item that was left of its opener.
        strip->setCurrentIndex(3);
        view.keepCurrent();
        const QString kept = view.currentItemId();
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{pdfId, kept, webId, newId}));
        QCOMPARE(tabItems(strip), (QStringList{pdfId, kept, webId, newId}));
        for (int i = 0; i < strip->count(); ++i)
            QVERIFY(!strip->startsTemporaryTabs(i));
    }

    void temporaryTabClosesWithoutAsking()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QPointer<ItemView> page = view.currentView();
        emit strip->closeRequested(3);
        QVERIFY(questions.isEmpty());
        QCOMPARE(view.temporaryCount(), 0);
        QVERIFY(page.isNull());
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        // The item that opened it is current again.
        QCOMPARE(view.currentItemId(), webId);

        // With other temporary tabs, the next one is current, else the one
        // before it.
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/c")));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/d")));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/e")));
        const QString d = strip->itemAt(4);
        strip->setCurrentIndex(3);
        view.closeCurrent();
        QCOMPARE(strip->itemAt(strip->currentIndex()), d);
        strip->setCurrentIndex(4);
        view.closeCurrent();
        QCOMPARE(strip->itemAt(strip->currentIndex()), d);
        view.closeCurrent();
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(view.temporaryCount(), 0);

        // closeCurrent() too.
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        view.closeCurrent();
        QVERIFY(questions.isEmpty());
        QCOMPARE(view.temporaryCount(), 0);
    }

    void keepMakesAnItem()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/kept")));
        HeavyView *page = heavy(view.currentView());
        page->context.setPageTitle(QStringLiteral("Kept page"));
        QSignalSpy current(&view, &TabGroupView::currentItemChanged);

        view.keepCurrent();

        const QStringList ids = itemIds(model.tabGroup(tabGroupId));
        QCOMPARE(ids.size(), 4);
        const QString kept = ids.at(1);
        QCOMPARE(ids, (QStringList{webId, kept, noteId, pdfId}));
        const Item *item = model.item(kept);
        QCOMPARE(item->kind, QStringLiteral("web"));
        QCOMPARE(item->config, urlConfig(QStringLiteral("https://example.com/kept")));
        QCOMPARE(item->title, QStringLiteral("Kept page"));
        QVERIFY(item->titleFromPage);
        QVERIFY(!item->addedAt.isEmpty());

        // The same view, now the item's.
        QCOMPARE(view.viewOf(kept), page);
        QCOMPARE(tabItems(strip), ids);
        QCOMPARE(view.temporaryCount(), 0);
        QVERIFY(!keepButton(strip, 1));
        QCOMPARE(viewStack(view)->count(), 4);
        QCOMPARE(view.currentItemId(), kept);
        QCOMPARE(current.count(), 1);
        QCOMPARE(page->context.itemId(), kept);
        QVERIFY(!page->context.isTemporary());

        // Its context now writes the item.
        page->context.updateConfig({{QStringLiteral("url"), QStringLiteral("https://example.com/kept")},
                                    {QStringLiteral("zoom"), 1.5}});
        QCOMPARE(model.item(kept)->config.value(QStringLiteral("zoom")).toDouble(), 1.5);
        QCOMPARE(view.viewOf(kept), page);
        page->context.setPageTitle(QStringLiteral("Kept page, later"));
        QCOMPARE(model.item(kept)->title, QStringLiteral("Kept page, later"));
        QCOMPARE(strip->tabText(1), QStringLiteral("Kept page, later"));

        // Keep on an item's tab does nothing.
        view.keepCurrent();
        QCOMPARE(model.tabGroup(tabGroupId)->items.size(), std::size_t(4));
    }

    void keepButtonKeeps()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/kept")));
        // Not current: the button keeps its own tab.
        view.setCurrentItem(pdfId);
        auto *button = qobject_cast<QToolButton *>(keepButton(strip, 3));
        QVERIFY(button);
        button->click();
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(model.tabGroup(tabGroupId)->items.size(), std::size_t(4));
        QCOMPARE(model.tabGroup(tabGroupId)->items.at(1).config, urlConfig(QStringLiteral("https://example.com/kept")));
        QCOMPARE(view.currentItemId(), pdfId);
    }

    // The tabs that a kept tab opened come from its item from then on.
    void keptTabKeepsItsTemporaryTabs()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        const QString b = strip->itemAt(4);
        strip->setCurrentIndex(3);
        view.keepCurrent();
        const QString kept = strip->itemAt(1);
        QVERIFY(!TabStrip::isTemporaryId(kept));
        QCOMPARE(tabItems(strip), (QStringList{webId, kept, noteId, pdfId, b}));
        model.moveItem(kept, tabGroupId, -1);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, kept, b}));
        strip->setCurrentIndex(4);
        view.keepCurrent();
        const QString keptB = view.currentItemId();
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId, kept, keptB}));
    }

    // Keep puts the item right of the item whose page opened the tab, also
    // through other temporary tabs, and through one that closed.
    void keepGoesRightOfItsOpener()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        const QString a = view.strip()->itemAt(3);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/c")));
        const QString c = view.strip()->itemAt(4);
        view.setCurrentItem(webId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        QCOMPARE(tabItems(strip).mid(3), (QStringList{a, c, strip->itemAt(5)}));

        view.keepCurrent();
        const QString keptB = view.currentItemId();
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, keptB, noteId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, keptB, noteId, pdfId, a, c}));
        // Through a later sync too.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Renamed");
        model.setItem(tabGroupId, item);
        QCOMPARE(tabItems(strip), (QStringList{webId, keptB, noteId, pdfId, a, c}));

        // c was opened from a, which closes: c still comes from the note.
        emit strip->closeRequested(strip->indexOfItem(a));
        strip->setCurrentIndex(strip->indexOfItem(c));
        view.keepCurrent();
        const QString keptC = view.currentItemId();
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, keptB, noteId, keptC, pdfId}));
        QCOMPARE(view.temporaryCount(), 0);
    }

    // A page opened from an item with its own profile is kept in it.
    void keptTabKeepsItsProfile()
    {
        model.reset(profilesData());
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        heavy(view.viewOf(webId))->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        HeavyView *page = heavy(view.currentView());
        QVERIFY(page && page->context.isTemporary());
        view.keepCurrent();
        const QString kept = strip->itemAt(1);
        QCOMPARE(model.item(kept)->profile, QStringLiteral("home"));
        QCOMPARE(profiles::ofItem(model, kept), QStringLiteral("home"));
        QCOMPARE(view.viewOf(kept), page);

        // From an item that inherits its profile, the new item names none.
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        page = heavy(view.currentView());
        view.keepCurrent();
        const QString inherited = view.currentItemId();
        QVERIFY(!inherited.isEmpty());
        QCOMPARE(model.item(inherited)->profile, QString());
        QCOMPARE(profiles::ofItem(model, inherited), QStringLiteral("work"));
        QCOMPARE(view.viewOf(inherited), page);
    }

    // Add Link to Tab Group: a new item right of the page's tab, without a
    // temporary tab, and the page's tab stays current.
    void addLinkAddsAnItem()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        HeavyView *page = heavy(view.viewOf(webId));
        QVERIFY(page->context.canAddLink());
        page->context.addLink(QUrl(QStringLiteral("https://example.com/linked")));

        const QStringList ids = itemIds(model.tabGroup(tabGroupId));
        QCOMPARE(ids.size(), 4);
        const QString added = ids.at(1);
        QCOMPARE(ids, (QStringList{webId, added, noteId, pdfId}));
        const Item *item = model.item(added);
        QCOMPARE(item->kind, QStringLiteral("web"));
        QCOMPARE(item->config, urlConfig(QStringLiteral("https://example.com/linked")));
        QVERIFY(item->titleFromPage);
        QCOMPARE(item->profile, QString());
        QCOMPARE(tabItems(strip), ids);
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(view.currentItemId(), webId);

        // From a temporary tab, the item goes right of it, before the next
        // item.
        page->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/temporary")));
        HeavyView *temporary = heavy(view.currentView());
        QVERIFY(temporary && temporary->context.isTemporary());
        temporary->context.addLink(QUrl(QStringLiteral("https://example.com/second")));
        const QStringList after = itemIds(model.tabGroup(tabGroupId));
        QCOMPARE(after.size(), 5);
        QCOMPARE(model.item(after.at(1))->config, urlConfig(QStringLiteral("https://example.com/second")));
        QCOMPARE(after.mid(2), (QStringList{added, noteId, pdfId}));
        QCOMPARE(view.temporaryCount(), 1);
        QCOMPARE(view.currentView(), temporary);
    }

    void addedLinkKeepsItsProfile()
    {
        model.reset(profilesData());
        TabGroupView view(*services, tabGroupId);
        heavy(view.viewOf(webId))->context.addLink(QUrl(QStringLiteral("https://example.com/a")));
        const QString added = itemIds(model.tabGroup(tabGroupId)).at(1);
        QCOMPARE(model.item(added)->profile, QStringLiteral("home"));

        // From a page in the tab group's profile, the new item names none.
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/temporary")));
        HeavyView *temporary = heavy(view.currentView());
        QVERIFY(temporary && temporary->context.isTemporary());
        temporary->context.addLink(QUrl(QStringLiteral("https://example.com/b")));
        const QStringList ids = itemIds(model.tabGroup(tabGroupId));
        const QString inherited = ids.at(ids.indexOf(noteId) + 1);
        QCOMPARE(model.item(inherited)->config, urlConfig(QStringLiteral("https://example.com/b")));
        QCOMPARE(model.item(inherited)->profile, QString());
        QCOMPARE(profiles::ofItem(model, inherited), QStringLiteral("work"));
    }

    // Reorder, close, drops and paste.

    void reorderMovesItems()
    {
        TabGroupView view(*services, tabGroupId);
        view.resize(800, 400);
        view.show();
        TabStrip *strip = view.strip();
        QWidget *web = view.viewOf(webId);
        QSignalSpy written(&model, &Model::taskChanged);
        dragTab(strip, 0, 2);
        // One write, when the tab is let go.
        QCOMPARE(written.count(), 1);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{noteId, pdfId, webId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId, webId}));
        QCOMPARE(view.viewOf(webId), web);
        dragTab(strip, 2, 1);
        QCOMPARE(written.count(), 2);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{noteId, webId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, webId, pdfId}));
    }

    // The selected tabs move with the one dragged, in their order, before
    // the item right of where it is let go, in one move each.
    void selectedTabsDragTogether()
    {
        TabGroupView view(*services, tabGroupId);
        view.resize(800, 400);
        view.show();
        TabStrip *strip = view.strip();
        strip->setSelectedIds({noteId});
        QCOMPARE(strip->selectedIds(), (QStringList{webId, noteId}));
        dragTab(strip, 0, 2);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{pdfId, webId, noteId}));
        QCOMPARE(tabItems(strip), (QStringList{pdfId, webId, noteId}));
        QCOMPARE(strip->selectedIds(), (QStringList{webId, noteId}));
    }

    // Temporary tabs move among themselves; one let go among the items goes
    // back after them. An item let go among the temporary tabs goes last of
    // the items. Neither writes the items' order unless it changed.
    void draggedTabsKeepTheTemporaryTabsLast()
    {
        TabGroupView view(*services, tabGroupId);
        view.resize(800, 400);
        view.show();
        TabStrip *strip = view.strip();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        const QString a = strip->itemAt(3);
        const QString b = strip->itemAt(4);
        QSignalSpy written(&model, &Model::taskChanged);

        dragTab(strip, 3, 1);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, a, b}));
        dragTab(strip, 3, 4);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, b, a}));
        QCOMPARE(written.count(), 0);
        QVERIFY(strip->startsTemporaryTabs(3));
        // The tabs are measured again: the first one has the separator's gap.
        heavy(view.viewOf(a))->context.setPageTitle(QStringLiteral("Page"));
        heavy(view.viewOf(b))->context.setPageTitle(QStringLiteral("Page"));
        QCOMPARE(strip->tabRect(3).width() - strip->tabRect(4).width(), TabStrip::separatorGap);
        // A sync keeps the order made.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Renamed");
        model.setItem(tabGroupId, item);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId, b, a}));

        written.clear();
        dragTab(strip, 0, 4);
        QCOMPARE(written.count(), 1);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{noteId, pdfId, webId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId, webId, b, a}));
        // The last item let go among them: nothing to write.
        dragTab(strip, 2, 3);
        QCOMPARE(written.count(), 1);
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId, webId, b, a}));
    }

    // The order is written once, from the dragged tab, though QTabBar
    // reports each tab passed with tabMoved() during the drag.
    void reorderIgnoresMovesDuringTheDrag()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        QSignalSpy written(&model, &Model::taskChanged);
        // The web page passes the note, then the PDF.
        strip->moveTab(1, 0);
        strip->moveTab(2, 1);
        QCOMPARE(written.count(), 0);
        emit strip->tabDragged(webId);
        QCOMPARE(written.count(), 1);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{noteId, pdfId, webId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId, webId}));
    }

    // An item's tab does not close, with a middle click, Ctrl+W or the
    // selection: the item is removed from the sidebar only.
    void itemTabsDoNotClose()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        QSignalSpy undo(actions.get(), &EntityActions::undoOffered);
        emit strip->closeRequested(1);
        view.setCurrentItem(pdfId);
        view.closeCurrent();
        modifiers = Qt::ShiftModifier;
        strip->setSelectedIds({webId, noteId});
        view.closeCurrent();
        QVERIFY(questions.isEmpty());
        QCOMPARE(undo.count(), 0);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));
    }

    void dropsAddPages()
    {
        TabGroupView view(*services, tabGroupId);
        emit view.strip()->urlsDropped(1, {QUrl(QStringLiteral("https://a.example.com/")),
                                           QUrl(QStringLiteral("ftp://files.example.com/x")),
                                           QUrl(QStringLiteral("https://b.example.com/"))});
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        QCOMPARE(tabGroup->items.size(), std::size_t(5));
        const Item &a = tabGroup->items.at(1);
        const Item &b = tabGroup->items.at(2);
        QCOMPARE(a.config, urlConfig(QStringLiteral("https://a.example.com/")));
        QCOMPARE(a.title, QStringLiteral("a.example.com"));
        QVERIFY(a.titleFromPage);
        QCOMPARE(b.config, urlConfig(QStringLiteral("https://b.example.com/")));
        QCOMPARE(tabGroup->items.at(3).id, noteId);
        QCOMPARE(view.currentItemId(), a.id);

        // At the end of the strip.
        emit view.strip()->urlsDropped(view.strip()->count(), {QUrl(QStringLiteral("https://c.example.com/"))});
        QCOMPARE(model.tabGroup(tabGroupId)->items.back().config, urlConfig(QStringLiteral("https://c.example.com/")));
    }

    void pasteAddsAfterTheCurrentTab()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QGuiApplication::clipboard()->setText(QStringLiteral("https://c.example.com/\nnot an address"));
        view.pasteAddress();
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        QCOMPARE(tabGroup->items.size(), std::size_t(4));
        QCOMPARE(tabGroup->items.at(2).config, urlConfig(QStringLiteral("https://c.example.com/")));
        QCOMPARE(view.currentItemId(), tabGroup->items.at(2).id);

        // Nothing to paste.
        QGuiApplication::clipboard()->setText(QStringLiteral("just words"));
        view.pasteAddress();
        QCOMPARE(model.tabGroup(tabGroupId)->items.size(), std::size_t(4));
    }

    // Ctrl+V reaches the strip after a click on a tab.
    void pasteAfterAClickOnATab()
    {
        TabGroupView view(*services, tabGroupId);
        view.resize(800, 400);
        view.show();
        view.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        TabStrip *strip = view.strip();
        QTest::mouseClick(strip, Qt::LeftButton, Qt::NoModifier, strip->tabRect(1).center());
        QCOMPARE(view.currentItemId(), noteId);
        QVERIFY(strip->hasFocus());
        QGuiApplication::clipboard()->setText(QStringLiteral("https://pasted.example.com/"));
        QTest::keyClick(view.windowHandle(), Qt::Key_V, Qt::ControlModifier);
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        QCOMPARE(tabGroup->items.size(), std::size_t(4));
        QCOMPARE(tabGroup->items.at(2).config, urlConfig(QStringLiteral("https://pasted.example.com/")));
    }

    // The tab menu.

    void tabMenus()
    {
        TabGroupView view(*services, tabGroupId);
        QGuiApplication::clipboard()->clear();
        QCOMPARE(menuTexts(view, 0),
                 (QStringList{QStringLiteral("Duplicate"), QStringLiteral("Rename…"), QStringLiteral("-"),
                              QStringLiteral("Reload"), QStringLiteral("(Back to Saved)"),
                              QStringLiteral("(Rename to Page Title)"), QStringLiteral("(Reset Zoom)"), QStringLiteral("Mobile Version"),
                              QStringLiteral("Report Newer Chrome Version"),
                              QStringLiteral("Open Only in Browser"), QStringLiteral("-"),
                              QStringLiteral("Copy Address"), QStringLiteral("(Open in Browser)"),
                              QStringLiteral("Move to…"), QStringLiteral("Add to Focus"), QStringLiteral("Add to Favorites")}));
        // A note has no address.
        QCOMPARE(menuTexts(view, 1),
                 (QStringList{QStringLiteral("Duplicate"), QStringLiteral("Rename…"), QStringLiteral("-"),
                              QStringLiteral("(Copy Address)"), QStringLiteral("(Open in Browser)"),
                              QStringLiteral("Move to…"), QStringLiteral("Add to Focus"), QStringLiteral("Add to Favorites")}));
        QCOMPARE(menuTexts(view, -1), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note"),
                                                   QStringLiteral("-"), QStringLiteral("(Paste Address)")}));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QCOMPARE(menuTexts(view, 3),
                 (QStringList{QStringLiteral("Keep"), QStringLiteral("-"), QStringLiteral("Reload"),
                              QStringLiteral("(Back to Saved)"), QStringLiteral("-"), QStringLiteral("Copy Address"),
                              QStringLiteral("(Open in Browser)"), QStringLiteral("-"), QStringLiteral("Close Tab")}));
    }

    // Rename to Page Title gives an item its page's title once, enabled
    // while the page shows a title other than the item's; titleFromPage
    // stays as it was. Temporary tabs, which have no item, lack it.
    void renameToPageTitle()
    {
        TabGroupView view(*services, tabGroupId);
        auto *web = heavy(view.viewOf(webId));
        const QString before = model.item(webId)->title;
        const bool fromPage = model.item(webId)->titleFromPage;
        web->title = before;
        QVERIFY(menuTexts(view, 0).contains(QStringLiteral("(Rename to Page Title)")));
        web->title = QStringLiteral("Merge request 13500");
        QVERIFY(menuTexts(view, 0).contains(QStringLiteral("Rename to Page Title")));
        menuTexts(view, 0, QStringLiteral("Rename to Page Title"));
        QCOMPARE(model.item(webId)->title, QStringLiteral("Merge request 13500"));
        QCOMPARE(model.item(webId)->titleFromPage, fromPage);

        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        const QStringList temporary = menuTexts(view, view.strip()->count() - 1);
        QVERIFY(!temporary.contains(QStringLiteral("(Rename to Page Title)")));
        QVERIFY(!temporary.contains(QStringLiteral("Rename to Page Title")));
    }

    // The menu of a selected tab acts on every selected tab; the menu of a
    // tab outside the selection on that tab alone. Only the temporary tabs
    // of a selection close, with the menu or Ctrl+W.
    void selectedTabsMenu()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        strip->setSelectedIds({pdfId});
        QCOMPARE(strip->selectedIds(), (QStringList{webId, pdfId}));
        QCOMPARE(menuTexts(view, 2),
                 (QStringList{QStringLiteral("Reload"), QStringLiteral("(Back to Saved)"),
                              QStringLiteral("(Rename to Page Titles)"), QStringLiteral("(Reset Zoom)"),
                              QStringLiteral("Mobile Version"), QStringLiteral("Report Newer Chrome Version"),
                              QStringLiteral("Open Only in Browser"), QStringLiteral("-"), QStringLiteral("Copy Addresses"),
                              QStringLiteral("(Open in Browser)"),
                              QStringLiteral("Move to…"), QStringLiteral("Add to Focus"), QStringLiteral("Add to Favorites")}));
        QCOMPARE(menuTexts(view, 1).first(), QStringLiteral("Duplicate"));

        auto *web = heavy(view.viewOf(webId));
        web->away = true;
        menuTexts(view, 0, QStringLiteral("Back to Saved"));
        QCOMPARE(web->backs, 1);
        menuTexts(view, 0, QStringLiteral("Reload"));
        QCOMPARE(web->reloads, 1);
        menuTexts(view, 0, QStringLiteral("Copy Addresses"));
        QVERIFY(QGuiApplication::clipboard()->text().startsWith(QStringLiteral("https://gitlab.com/mr/13500")));

        // With temporary tabs in the selection.
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/b")));
        QCOMPARE(view.temporaryCount(), 2);
        strip->setSelectedIds({webId, strip->itemAt(3), strip->itemAt(4)});
        QCOMPARE(strip->selectedIds().size(), 3);
        QCOMPARE(menuTexts(view, 0).constLast(), QStringLiteral("Close 2 Temporary Tabs"));
        menuTexts(view, 0, QStringLiteral("Close 2 Temporary Tabs"));
        QVERIFY(questions.isEmpty());
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));

        // Ctrl+W closes the selected temporary tabs only.
        view.setCurrentItem(webId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/c")));
        const QString temporary = view.currentItemId();
        strip->setSelectedIds({webId, temporary});
        QCOMPARE(menuTexts(view, 0).constLast(), QStringLiteral("Close Temporary Tab"));
        view.closeCurrent();
        QVERIFY(questions.isEmpty());
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
    }

    // Mobile Version is for web page items, not for notes or temporary tabs.
    // It is checked when every selected web page item shows it, and choosing
    // it sets all of them to the opposite.
    void mobileVersionFromTheMenu()
    {
        const QString secondWebId = QStringLiteral("e0000000-0000-4000-8000-0000000000aa");
        TabGroup changed = tabGroup();
        changed.items.push_back(makeItem(secondWebId, QStringLiteral("web"), QStringLiteral("Second"),
                                         urlConfig(QStringLiteral("https://example.com/second"))));
        model.setTabGroup(taskId, changed);

        TabGroupView view(*services, tabGroupId);
        QWidget *webView = view.viewOf(webId);
        TabStrip *strip = view.strip();
        const int webIndex = strip->indexOfItem(webId);
        const int secondIndex = strip->indexOfItem(secondWebId);
        QVERIFY(!menuTexts(view, strip->indexOfItem(noteId)).contains(QStringLiteral("Mobile Version")));

        menuTexts(view, webIndex, QStringLiteral("Mobile Version"));
        QCOMPARE(model.item(webId)->config.value(QStringLiteral("mobile")), QJsonValue(true));
        QCOMPARE(model.item(webId)->config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://gitlab.com/mr/13500"));
        QVERIFY(menuTexts(view, webIndex).contains(QStringLiteral("Mobile Version ✓")));

        // Some of the selection shows it: the entry is not checked, and puts
        // all of them in the mobile version. The note is left alone.
        strip->setSelectedIds({webId, noteId, secondWebId});
        QVERIFY(menuTexts(view, secondIndex).contains(QStringLiteral("Mobile Version")));
        menuTexts(view, secondIndex, QStringLiteral("Mobile Version"));
        QVERIFY(model.item(webId)->config.value(QStringLiteral("mobile")).toBool());
        QVERIFY(model.item(secondWebId)->config.value(QStringLiteral("mobile")).toBool());
        QVERIFY(!model.item(noteId)->config.contains(QStringLiteral("mobile")));

        // All of them show it: choosing it removes the key from each.
        QVERIFY(menuTexts(view, secondIndex).contains(QStringLiteral("Mobile Version ✓")));
        menuTexts(view, secondIndex, QStringLiteral("Mobile Version"));
        QVERIFY(!model.item(webId)->config.contains(QStringLiteral("mobile")));
        QVERIFY(!model.item(secondWebId)->config.contains(QStringLiteral("mobile")));

        // The views follow the config without being made again.
        QCOMPARE(view.viewOf(webId), webView);
    }

    // Open Only in Browser is for web page items, not for notes or temporary
    // tabs. Turning it on makes the view again without a page; turning it
    // off makes a page again, which loads while it is the shown tab.
    void browserOnlyFromTheMenu()
    {
        const QString entry = QStringLiteral("Open Only in Browser");
        TabGroupView view(*services, tabGroupId);
        view.show();
        view.setCurrentItem(webId);
        TabStrip *strip = view.strip();
        const int webIndex = strip->indexOfItem(webId);
        QVERIFY(!menuTexts(view, strip->indexOfItem(noteId)).contains(entry));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QVERIFY(!menuTexts(view, strip->count() - 1).contains(entry));
        view.setCurrentItem(webId);
        QVERIFY(heavy(view.viewOf(webId))->loaded);

        menuTexts(view, webIndex, entry);
        QCOMPARE(model.item(webId)->config.value(QStringLiteral("browserOnly")), QJsonValue(true));
        QVERIFY(!view.viewOf(webId)->isHeavy());
        QCOMPARE(view.currentView(), view.viewOf(webId));
        QVERIFY(menuTexts(view, webIndex).contains(entry + QStringLiteral(" ✓")));
        // A view without a page has no Reload.
        QVERIFY(!menuTexts(view, webIndex).contains(QStringLiteral("Reload")));

        menuTexts(view, webIndex, entry);
        QVERIFY(!model.item(webId)->config.contains(QStringLiteral("browserOnly")));
        QVERIFY(view.viewOf(webId)->isHeavy());
        QCOMPARE(view.currentView(), view.viewOf(webId));
        QVERIFY(heavy(view.viewOf(webId))->loaded);
    }

    // Making the current tab's view again does not load the page that the
    // stack shows meanwhile, and the new page loads once shown.
    void remakingTheCurrentViewLoadsNoOtherPage()
    {
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(*services, tabGroupId);
        view.show();
        view.setCurrentItem(pageId(1));
        HeavyView *second = heavy(view.viewOf(pageId(2)));
        second->unload();

        Item item = *model.item(pageId(1));
        item.config = withBrowserOnly(item.config, true);
        model.setItem(tabGroupId, item);
        QVERIFY(!view.viewOf(pageId(1))->isHeavy());
        QCOMPARE(view.currentView(), view.viewOf(pageId(1)));
        QVERIFY(!second->loaded);

        item.config = withBrowserOnly(item.config, false);
        model.setItem(tabGroupId, item);
        QVERIFY(heavy(view.viewOf(pageId(1)))->loaded);
        QVERIFY(!second->loaded);
    }

    // A focus tab group keeps all its pages loaded: a page that opened only
    // in the browser loads as soon as the setting is off, shown or not.
    void focusLoadsAPageThatNoLongerOpensInTheBrowser()
    {
        model.reset(modelData(pagesTabGroup(2)));
        Item item = *model.item(pageId(2));
        item.config = withBrowserOnly(item.config, true);
        model.setItem(tabGroupId, item);
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2)}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        view.startLoading();
        QVERIFY(heavy(view.viewOf(pageId(1)))->loaded);
        QVERIFY(!view.viewOf(pageId(2))->isHeavy());

        item.config = withBrowserOnly(item.config, false);
        model.setItem(tabGroupId, item);
        QVERIFY(heavy(view.viewOf(pageId(2)))->loaded);
    }

    // Report Newer Chrome Version is for web page items, not for notes or
    // temporary tabs. It is checked when every selected web page item
    // reports it, and choosing it sets all of them to the opposite.
    void newerChromeFromTheMenu()
    {
        const QString secondWebId = QStringLiteral("e0000000-0000-4000-8000-0000000000ac");
        TabGroup changed = tabGroup();
        changed.items.push_back(makeItem(secondWebId, QStringLiteral("web"), QStringLiteral("Second"),
                                         urlConfig(QStringLiteral("https://example.com/second"))));
        model.setTabGroup(taskId, changed);

        const QString entry = QStringLiteral("Report Newer Chrome Version");
        const QString checked = entry + QStringLiteral(" ✓");
        TabGroupView view(*services, tabGroupId);
        QWidget *webView = view.viewOf(webId);
        TabStrip *strip = view.strip();
        const int webIndex = strip->indexOfItem(webId);
        const int secondIndex = strip->indexOfItem(secondWebId);
        QVERIFY(!menuTexts(view, strip->indexOfItem(noteId)).contains(entry));
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QVERIFY(!menuTexts(view, strip->count() - 1).contains(entry));

        menuTexts(view, webIndex, entry);
        QCOMPARE(model.item(webId)->config.value(QStringLiteral("newerChrome")), QJsonValue(true));
        QCOMPARE(model.item(webId)->config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://gitlab.com/mr/13500"));
        QVERIFY(menuTexts(view, webIndex).contains(checked));
        QVERIFY(!model.item(secondWebId)->config.contains(QStringLiteral("newerChrome")));

        // Some of the selection reports it: choosing it sets all of them.
        strip->setSelectedIds({webId, noteId, secondWebId});
        QVERIFY(menuTexts(view, secondIndex).contains(entry));
        menuTexts(view, secondIndex, entry);
        QVERIFY(model.item(secondWebId)->config.value(QStringLiteral("newerChrome")).toBool());
        QVERIFY(!model.item(noteId)->config.contains(QStringLiteral("newerChrome")));

        // All of them report it: choosing it removes the key from each.
        menuTexts(view, secondIndex, entry);
        QVERIFY(!model.item(webId)->config.contains(QStringLiteral("newerChrome")));
        QVERIFY(!model.item(secondWebId)->config.contains(QStringLiteral("newerChrome")));

        QCOMPARE(view.viewOf(webId), webView);
    }

    // Reset Zoom is enabled while a selected web page item keeps a zoom,
    // and removes the key from each.
    void resetZoomFromTheMenu()
    {
        const QString secondWebId = QStringLiteral("e0000000-0000-4000-8000-0000000000ab");
        TabGroup changed = tabGroup();
        QJsonObject zoomed = urlConfig(QStringLiteral("https://example.com/zoomed"));
        zoomed.insert(QStringLiteral("zoom"), 1.5);
        zoomed.insert(QStringLiteral("mobile"), true);
        changed.items.push_back(makeItem(secondWebId, QStringLiteral("web"), QStringLiteral("Zoomed"), zoomed));
        model.setTabGroup(taskId, changed);

        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        const int webIndex = strip->indexOfItem(webId);
        const int secondIndex = strip->indexOfItem(secondWebId);
        QVERIFY(menuTexts(view, webIndex).contains(QStringLiteral("(Reset Zoom)")));
        QVERIFY(!menuTexts(view, strip->indexOfItem(noteId)).contains(QStringLiteral("Reset Zoom")));

        strip->setSelectedIds({webId, secondWebId});
        QVERIFY(menuTexts(view, secondIndex).contains(QStringLiteral("Reset Zoom")));
        menuTexts(view, secondIndex, QStringLiteral("Reset Zoom"));
        QJsonObject expected = urlConfig(QStringLiteral("https://example.com/zoomed"));
        expected.insert(QStringLiteral("mobile"), true);
        QCOMPARE(model.item(secondWebId)->config, expected);
        QCOMPARE(model.item(webId)->config, urlConfig(QStringLiteral("https://gitlab.com/mr/13500")));
        QVERIFY(menuTexts(view, secondIndex).contains(QStringLiteral("(Reset Zoom)")));
    }

    void tabMenuCommands()
    {
        TabGroupView view(*services, tabGroupId);
        menuTexts(view, 0, QStringLiteral("Copy Address"));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("https://gitlab.com/mr/13500"));

        menuTexts(view, 0, QStringLiteral("Duplicate"));
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        QCOMPARE(tabGroup->items.size(), std::size_t(4));
        QCOMPARE(tabGroup->items.at(1).config, tabGroup->items.at(0).config);
        QVERIFY(tabGroup->items.at(1).id != webId);
        QCOMPARE(tabItems(view.strip()), itemIds(tabGroup));

        // Paste Address on the empty strip adds after the current tab.
        QGuiApplication::clipboard()->setText(QStringLiteral("https://pasted.example.com/"));
        menuTexts(view, -1, QStringLiteral("Paste Address"));
        QCOMPARE(model.tabGroup(tabGroupId)->items.at(1).config, urlConfig(QStringLiteral("https://pasted.example.com/")));

        // Keep on a temporary tab.
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        const int index = view.strip()->currentIndex();
        menuTexts(view, index, QStringLiteral("Keep"));
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(model.tabGroup(tabGroupId)->items.size(), std::size_t(6));
    }

    void openInBrowserFromTheMenu()
    {
        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        PageServices local = servicesWith({nullptr, nullptr, nullptr, &opener});
        TabGroupView view(local, tabGroupId);
        QStringList texts = menuTexts(view, 0, opener.actionText());
        QVERIFY(texts.contains(opener.actionText()));
        QCOMPARE(opened, (QList<QUrl>{QUrl(QStringLiteral("https://gitlab.com/mr/13500"))}));

        // A page's context opens through the opener too.
        heavy(view.viewOf(webId))->context.openInBrowser({QUrl(QStringLiteral("https://example.com/x"))});
        QCOMPARE(opened.size(), 2);
    }

    // Loading.

    void stagedLoadingOrder()
    {
        model.reset(modelData(pagesTabGroup(6)));
        TabGroupView view(*services, tabGroupId);
        view.resize(400, 300);
        view.setCurrentItem(pageId(3));
        QVERIFY(loadOrder.isEmpty());

        view.show();
        // The current page first, then three at once to its right.
        QCOMPARE(loadOrder, (QStringList{pageUrl(3), pageUrl(4), pageUrl(5), pageUrl(6)}));
        // Each that finishes lets the next start: those left of the current one.
        heavy(view.viewOf(pageId(5)))->finish();
        QCOMPARE(loadOrder.size(), 5);
        QCOMPARE(loadOrder.last(), pageUrl(1));
        heavy(view.viewOf(pageId(3)))->finish();   // not one the loader waits for
        QCOMPARE(loadOrder.size(), 5);
        heavy(view.viewOf(pageId(4)))->finish();
        QCOMPARE(loadOrder.last(), pageUrl(2));
        QCOMPARE(loadOrder.size(), 6);

        // Shown again later, nothing loads twice.
        view.hide();
        view.show();
        QCOMPARE(loadOrder.size(), 6);
    }

    void unloadedViewLoadsWhenShown()
    {
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(*services, tabGroupId);
        view.show();
        HeavyView *first = heavy(view.viewOf(pageId(1)));
        HeavyView *second = heavy(view.viewOf(pageId(2)));
        QVERIFY(first->loaded);
        QVERIFY(second->loaded);
        second->unload();
        view.setCurrentItem(pageId(2));
        QVERIFY(second->loaded);
        // While hidden, a view that becomes current loads when the tab group shows.
        view.hide();
        first->unload();
        view.setCurrentItem(pageId(1));
        QVERIFY(!first->loaded);
        view.show();
        QVERIFY(first->loaded);
    }

    // The first view of an empty tab group becomes the stack's current
    // widget, and so shows, as it is put in the stack: shown, it loads, as
    // the + button's new tab and a page added by sync do.
    void firstViewOfAnEmptyTabGroupLoads()
    {
        model.reset(modelData(pagesTabGroup(0)));
        TabGroupView view(*services, tabGroupId);
        view.show();
        QCOMPARE(view.strip()->count(), 0);
        view.addBlankPage();
        HeavyView *blank = heavy(view.currentView());
        QVERIFY(blank);
        QVERIFY(blank->isVisible());
        QVERIFY(blank->loaded);

        // Added by a change of the model, as sync brings it.
        model.reset(modelData(pagesTabGroup(0)));
        QCOMPARE(view.strip()->count(), 0);
        TabGroup synced = pagesTabGroup(1);
        Task changed = task({synced});
        model.setTask(changed);
        HeavyView *page = heavy(view.viewOf(pageId(1)));
        QVERIFY(page);
        QVERIFY(page->isVisible());
        QVERIFY(page->loaded);

        // While the tab group is hidden it waits to be shown.
        view.hide();
        model.reset(modelData(pagesTabGroup(0)));
        loadOrder.clear();
        model.setTask(changed);
        page = heavy(view.viewOf(pageId(1)));
        QVERIFY(page);
        QVERIFY(!page->loaded);
        view.show();
        QVERIFY(page->loaded);
        QCOMPARE(loadOrder, QStringList{pageUrl(1)});
    }

    void unloadedTabIconIsNotDimmed()
    {
        TabGroupView view(*services, tabGroupId);
        TabStrip *strip = view.strip();
        HeavyView *web = heavy(view.viewOf(webId));
        QVERIFY(!web->loaded);
        QCOMPARE(imageOf(strip, strip->tabIcon(0)), imageOf(strip, lineIcon(QStringLiteral("page"))));
        QCOMPARE(imageOf(strip, strip->tabIcon(1)), imageOf(strip, lineIcon(QStringLiteral("note"))));
        QCOMPARE(imageOf(strip, strip->tabIcon(2)), imageOf(strip, lineIcon(QStringLiteral("unknown"))));
        web->load();
        QCOMPARE(imageOf(strip, strip->tabIcon(0)), imageOf(strip, lineIcon(QStringLiteral("page"))));

        // The page's own icon, the same when unloaded.
        web->context.setPageIcon(redIcon());
        QCOMPARE(imageOf(strip, strip->tabIcon(0)), imageOf(strip, redIcon()));
        web->unload();
        QCOMPARE(imageOf(strip, strip->tabIcon(0)), imageOf(strip, redIcon()));
    }

    void viewPoolLimitsLoading()
    {
        ViewPool pool;
        pool.setLimit(1);
        PageServices local = servicesWith({nullptr, &pool, nullptr, nullptr});
        model.reset(modelData(pagesTabGroup(4)));
        auto view = std::make_unique<TabGroupView>(local, tabGroupId);
        view->resize(400, 300);
        view->show();
        // The current page, then one hidden page reaches the limit.
        QCOMPARE(loadOrder, (QStringList{pageUrl(1), pageUrl(2)}));
        QVERIFY(pool.contains(view->viewOf(pageId(1))));
        QVERIFY(pool.contains(view->viewOf(pageId(2))));
        QCOMPARE(pool.hiddenCount(), 1);
        QVERIFY(pool.isFull());

        // Another tab shown: it loads, and the page hidden longest unloads.
        view->setCurrentItem(pageId(4));
        QVERIFY(heavy(view->viewOf(pageId(4)))->loaded);
        QVERIFY(heavy(view->viewOf(pageId(1)))->loaded);
        QVERIFY(!heavy(view->viewOf(pageId(2)))->loaded);
        QVERIFY(!pool.contains(view->viewOf(pageId(2))));
        QCOMPARE(imageOf(view->strip(), view->strip()->tabIcon(1)),
                 imageOf(view->strip(), lineIcon(QStringLiteral("page"))));

        // A view that goes leaves the pool first.
        model.removeItem(pageId(1));
        QCOMPARE(pool.hiddenCount(), 0);
        view.reset();
        QCOMPARE(pool.hiddenCount(), 0);
    }

    void profileClearingUnloadsItsPages()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        ProfileManager manager(folder.path());
        PageServices local = servicesWith({&manager, nullptr, nullptr, nullptr});
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(local, tabGroupId);
        view.show();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        HeavyView *temporary = heavy(view.currentView());
        view.setCurrentItem(pageId(1));
        HeavyView *first = heavy(view.viewOf(pageId(1)));
        HeavyView *second = heavy(view.viewOf(pageId(2)));
        QVERIFY(first->loaded && second->loaded && temporary->loaded);

        // Another profile: nothing.
        emit manager.profileClearing(QStringLiteral("other profile"));
        QVERIFY(first->loaded && second->loaded && temporary->loaded);

        const QString profile = profiles::ofItem(model, pageId(1));
        emit manager.profileClearing(profile);
        QVERIFY(!first->loaded);
        QVERIFY(!second->loaded);
        QVERIFY(!temporary->loaded);
        // The current one loads again.
        emit manager.profileCleared(profile);
        QVERIFY(first->loaded);
        QVERIFY(!second->loaded);
        QVERIFY(!temporary->loaded);
    }

    // A hidden tab group loads its current page when it is shown, not when
    // the profile is cleared.
    void profileClearedWhileHidden()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        ProfileManager manager(folder.path());
        PageServices local = servicesWith({&manager, nullptr, nullptr, nullptr});
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(local, tabGroupId);
        view.show();
        view.hide();
        HeavyView *first = heavy(view.viewOf(pageId(1)));
        QVERIFY(first->loaded);
        const QString profile = profiles::ofItem(model, pageId(1));
        emit manager.profileClearing(profile);
        QVERIFY(!first->loaded);
        emit manager.profileCleared(profile);
        QVERIFY(!first->loaded);
        view.show();
        QVERIFY(first->loaded);
    }

    // A focus tab group keeps all its pages loaded: after a profile's data
    // is cleared, its staged loading loads them all again, shown or not.
    void profileClearedReloadsAllFocusPages()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        ProfileManager manager(folder.path());
        PageServices local = servicesWith({&manager, nullptr, nullptr, nullptr});
        model.reset(modelData(pagesTabGroup(3)));
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2), pageId(3)}));
        TabGroupView view(local, focusId, TabGroupView::Source::Focus);
        view.startLoading();
        QList<HeavyView *> pages;
        for (int n = 1; n <= 3; ++n) {
            pages << heavy(view.viewOf(pageId(n)));
            QVERIFY(pages.last()->loaded);
        }
        const QString profile = profiles::ofItem(model, pageId(1));
        emit manager.profileClearing(profile);
        for (HeavyView *page : std::as_const(pages))
            QVERIFY(!page->loaded);
        emit manager.profileCleared(QStringLiteral("other profile"));
        for (HeavyView *page : std::as_const(pages))
            QVERIFY(!page->loaded);
        loadOrder.clear();
        emit manager.profileCleared(profile);
        QCOMPARE(loadOrder, (QStringList{pageUrl(1), pageUrl(2), pageUrl(3)}));
        for (HeavyView *page : std::as_const(pages))
            QVERIFY(page->loaded);
    }

    // The app stayed hidden: every page unloads, temporary tabs' too, and
    // nothing loads while it stays hidden. Shown again, only the current page
    // loads. See decision 0064.
    void hiddenAppUnloadsEveryPage()
    {
        PageUnloader unloader;
        unloader.setDelay(1);
        WebServices web;
        web.unloader = &unloader;
        PageServices local = servicesWith(web);
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(local, tabGroupId);
        view.show();
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        HeavyView *temporary = heavy(view.currentView());
        view.setCurrentItem(pageId(1));
        HeavyView *first = heavy(view.viewOf(pageId(1)));
        HeavyView *second = heavy(view.viewOf(pageId(2)));
        QVERIFY(first->loaded && second->loaded && temporary->loaded);

        // Hidden to the tray: the window hides, then the delay passes.
        view.hide();
        unloader.setHidden(true);
        QTRY_VERIFY(unloader.hasUnloaded());
        QVERIFY(!first->loaded);
        QVERIFY(!second->loaded);
        QVERIFY(!temporary->loaded);

        // The window shows first, then the shown page loads.
        view.show();
        QVERIFY(!first->loaded);
        unloader.setHidden(false);
        QVERIFY(first->loaded);
        QVERIFY(!second->loaded);
        QVERIFY(!temporary->loaded);
    }

    // Minimised, the view stays visible to Qt: the current page loads when
    // the window is restored.
    void minimisedLoadsItsCurrentPageWhenRestored()
    {
        PageUnloader unloader;
        unloader.setDelay(1);
        WebServices web;
        web.unloader = &unloader;
        PageServices local = servicesWith(web);
        model.reset(modelData(pagesTabGroup(2)));
        TabGroupView view(local, tabGroupId);
        view.show();
        HeavyView *first = heavy(view.viewOf(pageId(1)));
        QVERIFY(first->loaded);
        unloader.setHidden(true);
        QTRY_VERIFY(unloader.hasUnloaded());
        QVERIFY(!first->loaded);
        unloader.setHidden(false);
        QVERIFY(first->loaded);
    }

    // A focus tab group's pages unload too, its new tabs do not load while
    // the app is hidden, and all its pages load again, in stages, when it
    // shows.
    void hiddenAppUnloadsFocusPages()
    {
        PageUnloader unloader;
        unloader.setDelay(1);
        WebServices web;
        web.unloader = &unloader;
        PageServices local = servicesWith(web);
        model.reset(modelData(pagesTabGroup(3)));
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2)}));
        TabGroupView view(local, focusId, TabGroupView::Source::Focus);
        view.startLoading();
        QList<HeavyView *> pages;
        for (int n = 1; n <= 2; ++n) {
            pages << heavy(view.viewOf(pageId(n)));
            QVERIFY(pages.last()->loaded);
        }

        unloader.setHidden(true);
        QTRY_VERIFY(unloader.hasUnloaded());
        for (HeavyView *page : std::as_const(pages))
            QVERIFY(!page->loaded);
        // A tab added while hidden, as by sync, does not load.
        unloader.setDelay(60 * 1000);
        loadOrder.clear();
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2), pageId(3)}));
        HeavyView *third = heavy(view.viewOf(pageId(3)));
        QVERIFY(third);
        QVERIFY(loadOrder.isEmpty());

        unloader.setHidden(false);
        QCOMPARE(loadOrder, (QStringList{pageUrl(1), pageUrl(2), pageUrl(3)}));
    }

    // A removed profile's temporary tabs close; items' tabs stay, and are
    // made again when the workspace changes their profile.
    void profileRemovedClosesItsTemporaryTabs()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        ProfileManager manager(folder.path());
        PageServices local = servicesWith({&manager, nullptr, nullptr, nullptr});
        model.reset(profilesData());
        TabGroupView view(local, tabGroupId);
        TabStrip *strip = view.strip();
        heavy(view.viewOf(webId))->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/home")));
        QPointer<ItemView> inHome = view.currentView();
        view.setCurrentItem(noteId);
        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/work")));
        QPointer<ItemView> inWork = view.currentView();
        QCOMPARE(view.temporaryCount(), 2);

        emit manager.profileRemoved(QStringLiteral("home"));
        QCOMPARE(view.temporaryCount(), 1);
        QVERIFY(inHome.isNull());
        QVERIFY(!inWork.isNull());
        QCOMPARE(view.viewOf(strip->itemAt(3)), inWork.data());
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QVERIFY(view.viewOf(webId));
    }

    // Focus tab groups. The views call the real EntityActions, whose effect
    // on the model is checked where a test acts through the view.

    // The tabs are the visible references, in their order: an id of no item
    // gives no tab, an item of the Inbox has one, and the item of a trashed
    // task, or one an earlier focus tab group shows, has none.
    void focusTabsFollowTheReferences()
    {
        addOtherPlaces(model);
        model.setInboxEntry(inboxEntry());
        model.setFocusGroup(focusGroup(focusId, {noteId, farItemId, missingId, webId, inboxItemId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        QCOMPARE(view.source(), TabGroupView::Source::Focus);
        QCOMPARE(view.tabGroupId(), focusId);
        QCOMPARE(tabItems(strip), (QStringList{noteId, farItemId, webId, inboxItemId}));
        QCOMPARE(strip->tabText(0), QStringLiteral("Notes"));
        QCOMPARE(strip->tabText(3), QStringLiteral("Inbox page"));
        QVERIFY(heavy(view.viewOf(webId)));
        QCOMPARE(heavy(view.viewOf(inboxItemId))->url, QUrl(QStringLiteral("https://inbox.example.com/")));
        QPointer<ItemView> web = view.viewOf(webId);
        QPointer<ItemView> note = view.viewOf(noteId);

        // A new order: the same views.
        model.setFocusGroup(focusGroup(focusId, {webId, noteId, farItemId, inboxItemId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, farItemId, inboxItemId}));
        QCOMPARE(view.viewOf(webId), web.data());
        QCOMPARE(view.viewOf(noteId), note.data());

        // A renamed item, in its home or in the Inbox, renames its tab.
        Item renamed = *model.item(noteId);
        renamed.title = QStringLiteral("Meeting notes");
        model.setItem(tabGroupId, renamed);
        QCOMPARE(strip->tabText(1), QStringLiteral("Meeting notes"));
        InboxEntry entry = inboxEntry();
        entry.item.title = QStringLiteral("Inbox page, renamed");
        model.setInboxEntry(entry);
        QCOMPARE(strip->tabText(3), QStringLiteral("Inbox page, renamed"));

        // The far item's task goes to the trash, and comes back.
        Task far = *model.task(homeTaskId);
        far.trashedAt = trashedAt;
        model.setTask(far);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, inboxItemId}));
        far.trashedAt.clear();
        model.setTask(far);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, farItemId, inboxItemId}));

        // An earlier focus tab group that names the web page shows it.
        FocusGroup earlier = focusGroup(otherFocusId, {webId});
        earlier.order = -1;
        model.setFocusGroup(earlier);
        QCOMPARE(tabItems(strip), (QStringList{noteId, farItemId, inboxItemId}));
        QVERIFY(web.isNull());
        model.removeFocusGroup(otherFocusId);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, farItemId, inboxItemId}));

        // A removed item and Inbox entry lose their tabs.
        model.removeItem(noteId);
        model.removeInboxEntry(inboxEntryId);
        QCOMPARE(tabItems(strip), (QStringList{webId, farItemId}));
        QVERIFY(note.isNull());
    }

    // A task file that arrives after the focus file, as sync may bring them,
    // adds the tab of the item the focus tab group names; an Inbox entry
    // that arrives later does too.
    void focusTabAppearsWhenItsTaskArrives()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, farItemId, inboxItemId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        QCOMPARE(tabItems(strip), QStringList{webId});

        addOtherPlaces(model);   // adds the task that holds the far item
        QCOMPARE(tabItems(strip), (QStringList{webId, farItemId}));
        QCOMPARE(heavy(view.viewOf(farItemId))->url, QUrl(QStringLiteral("https://shop.example.com/lamps")));
        model.setInboxEntry(inboxEntry());
        QCOMPARE(tabItems(strip), (QStringList{webId, farItemId, inboxItemId}));
    }

    // The header takes the focus tab group's colour, mixed as a group's is;
    // a rename or a new colour is reported for the breadcrumb.
    void focusTintAndChanges()
    {
        FocusGroup group = focusGroup(focusId, {webId});
        group.colour = QStringLiteral("red");
        model.setFocusGroup(group);
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        const QPalette palette = QApplication::palette();
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(tints::tabGroupColour(QStringLiteral("red"), palette)));

        group.colour = QStringLiteral("#00aa00");
        model.setFocusGroup(group);
        QCOMPARE(view.header()->palette().color(QPalette::Window), expectedHeader(QColor(QStringLiteral("#00aa00"))));
        QCOMPARE(changed.count(), 1);
        group.name = QStringLiteral("Deep work");
        model.setFocusGroup(group);
        QCOMPARE(changed.count(), 2);
        // A change to a group of the hierarchy is not its own.
        Group work = *model.group(groupId);
        work.colour = QStringLiteral("#ff0000");
        model.setGroup(work);
        QCOMPARE(view.header()->palette().color(QPalette::Window), expectedHeader(QColor(QStringLiteral("#00aa00"))));
    }

    // A focus tab group gone from the model closes on the next turn of the
    // event loop, unless it came back meanwhile, as a reload may do.
    void focusGroupGoneCloses()
    {
        model.setFocusGroup(focusGroup(focusId, {webId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        model.removeFocusGroup(focusId);
        QCOMPARE(view.strip()->count(), 1);
        model.setFocusGroup(focusGroup(focusId, {webId}));
        QCoreApplication::processEvents();
        QCOMPARE(removed.count(), 0);

        model.removeFocusGroup(focusId);
        QTRY_COMPARE(removed.count(), 1);
    }

    // Its tabs have close buttons. Closing an item's tab, with its button,
    // Close Tab or Ctrl+W on the selected tabs, removes its reference, asks
    // nothing and removes nothing from the workspace. A temporary tab
    // closes as in a tab group.
    void focusTabsClose()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, noteId, pdfId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        QVERIFY(strip->isClosable());
        QSignalSpy undo(actions.get(), &EntityActions::undoOffered);

        // The close button.
        emit strip->closeRequested(0);
        QCOMPARE(focusIds(model, focusId), (QStringList{noteId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId}));
        // Close Tab in the tab's menu.
        menuTexts(view, 1, QStringLiteral("Close Tab"));
        QCOMPARE(focusIds(model, focusId), QStringList{noteId});
        QCOMPARE(tabItems(strip), QStringList{noteId});
        // Ctrl+W on the selected tabs.
        model.setFocusGroup(focusGroup(focusId, {webId, noteId, pdfId}));
        view.setCurrentItem(webId);
        strip->setSelectedIds({webId, pdfId});
        QCOMPARE(strip->selectedIds(), (QStringList{webId, pdfId}));
        view.closeCurrent();
        QCOMPARE(focusIds(model, focusId), QStringList{noteId});
        QCOMPARE(tabItems(strip), QStringList{noteId});

        QVERIFY(questions.isEmpty());
        QCOMPARE(undo.count(), 0);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));

        view.openTemporaryTab(QUrl(QStringLiteral("https://example.com/a")));
        QCOMPARE(view.temporaryCount(), 1);
        emit strip->closeRequested(strip->count() - 1);
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(focusIds(model, focusId), QStringList{noteId});
    }

    // Keep in a focus tab group puts the new item in the opener's home, right
    // of the opener there, and adds it to the focus tab group right of the
    // opener's tab. The temporary tab becomes the item's tab, with its page.
    void focusKeepGoesToTheOpenersHome()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, noteId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        heavy(view.viewOf(webId))->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/kept")));
        QCOMPARE(view.temporaryCount(), 1);
        QPointer<ItemView> page = view.currentView();
        QVERIFY(page);
        view.keepCurrent();
        const QStringList ids = itemIds(model.tabGroup(tabGroupId));
        QCOMPARE(ids.size(), 4);
        const QString kept = ids.at(1);
        QCOMPARE(ids, (QStringList{webId, kept, noteId, pdfId}));
        QCOMPARE(model.item(kept)->config, urlConfig(QStringLiteral("https://example.com/kept")));
        QCOMPARE(focusIds(model, focusId), (QStringList{webId, kept, noteId}));
        QCOMPARE(model.focusGroupOfItem(kept)->id, focusId);
        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, kept, noteId}));
        QCOMPARE(view.viewOf(kept), page.data());
        QCOMPARE(view.currentItemId(), kept);
    }

    // Keep and Add Link in a focus tab group change the opener's home task
    // and the focus file. When the focus file cannot be changed, neither
    // changes, the user is told, and the temporary tab stays.
    void focusKeepRefusedByTheFocusFile()
    {
        model.setFocusGroup(focusGroup(focusId, {noteId, webId}));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        QStringList informs;
        actions->setStore(&store);
        actions->setInform([&informs](const QString &text) { informs << text; });
        const QString focusFile = store::focusPath(focusId);
        QVERIFY(writeFile(folder.filePath(focusFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","name":"Focus work"})").arg(focusId).toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, focusFile), 10000);
        QCOMPARE(focusIds(model, focusId), (QStringList{noteId, webId}));

        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        HeavyView *web = heavy(view.viewOf(webId));
        web->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/kept")));
        QPointer<ItemView> page = view.currentView();
        view.keepCurrent();
        web->context.addLink(QUrl(QStringLiteral("https://example.com/link")));
        QCOMPARE(informs, QStringList(2, QStringLiteral("The focus tab group Focus work cannot be changed: its file "
                                                        "could not be read or was written by a newer version.")));
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(focusIds(model, focusId), (QStringList{noteId, webId}));
        QCOMPARE(view.temporaryCount(), 1);
        QCOMPARE(view.currentView(), page.data());
        actions->setStore(nullptr);
        actions->setInform([](const QString &) {});
    }

    void focusTabMenus()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, noteId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        QSignalSpy reveal(&view, &TabGroupView::revealRequested);
        QCOMPARE(menuTexts(view, 0),
                 (QStringList{QStringLiteral("Show in Sidebar"), QStringLiteral("Rename…"), QStringLiteral("-"),
                              QStringLiteral("Reload"), QStringLiteral("(Back to Saved)"), QStringLiteral("(Rename to Page Title)"),
                              QStringLiteral("(Reset Zoom)"), QStringLiteral("Mobile Version"),
                              QStringLiteral("Report Newer Chrome Version"),
                              QStringLiteral("Open Only in Browser"), QStringLiteral("-"),
                              QStringLiteral("Copy Address"), QStringLiteral("(Open in Browser)"),
                              QStringLiteral("Move to…"), QStringLiteral("Move to Focus"),
                              QStringLiteral("Add to Favorites"), QStringLiteral("-"), QStringLiteral("Close Tab")}));
        menuTexts(view, 1, QStringLiteral("Show in Sidebar"));
        QCOMPARE(reveal.count(), 1);
        QCOMPARE(reveal.at(0).at(0).toString(), noteId);
        QGuiApplication::clipboard()->clear();
        QCOMPARE(menuTexts(view, -1), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note"),
                                                   QStringLiteral("-"), QStringLiteral("(Paste Address)")}));
        view.strip()->setSelectedIds({webId, noteId});
        const QStringList selection = menuTexts(view, 1);
        QCOMPARE(selection.last(), QStringLiteral("Close 2 Tabs"));
        QVERIFY(selection.contains(QStringLiteral("Move to Focus")));
        QVERIFY(!selection.contains(QStringLiteral("Show in Sidebar")));
    }

    // Move to… on an Inbox item's tab files its entry in the tab group
    // chosen; the item keeps its id, so its tab stays, with its page. Show
    // in Sidebar has no row to show for it.
    void focusMoveToFilesAnInboxItem()
    {
        model.setInboxEntry(inboxEntry());
        model.setFocusGroup(focusGroup(focusId, {webId, inboxItemId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        QPointer<ItemView> page = view.viewOf(inboxItemId);
        QVERIFY(page);
        QStringList menu = menuTexts(view, 1);
        QVERIFY(menu.contains(QStringLiteral("(Show in Sidebar)")));
        QVERIFY(menu.contains(QStringLiteral("Move to…")));
        QVERIFY(menuTexts(view, 0).contains(QStringLiteral("Show in Sidebar")));

        actions->setExec([](QDialog &dialog) {
            auto *picker = qobject_cast<DestinationPicker *>(&dialog);
            if (!picker)
                return false;
            picker->choose(otherTabGroupId);
            return true;
        });
        menuTexts(view, 1, QStringLiteral("Move to…"));
        actions->setExec([](QDialog &) { return false; });
        QVERIFY(model.inboxEntries().empty());
        QCOMPARE(itemIds(model.tabGroup(otherTabGroupId)), QStringList{inboxItemId});
        QCOMPARE(focusIds(model, focusId), (QStringList{webId, inboxItemId}));
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, inboxItemId}));
        QCOMPARE(view.viewOf(inboxItemId), page.data());
        // Filed, it has a row to show.
        QVERIFY(menuTexts(view, 1).contains(QStringLiteral("Show in Sidebar")));
    }

    // Addresses dropped or pasted on a focus tab group make web page items
    // in new Inbox entries, referenced where they were let go, or after the
    // current tab. No tab group changes.
    void focusAddressesMakeInboxItems()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, noteId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        emit strip->urlsDropped(1, {QUrl(QStringLiteral("https://a.example.com/")),
                                    QUrl(QStringLiteral("ftp://files.example.com/x"))});
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(model.inboxEntries().size(), std::size_t(1));
        const Item dropped = model.inboxEntries().front()->item;
        QCOMPARE(dropped.config, urlConfig(QStringLiteral("https://a.example.com/")));
        QCOMPARE(dropped.title, QStringLiteral("a.example.com"));
        QVERIFY(dropped.titleFromPage);
        QCOMPARE(focusIds(model, focusId), (QStringList{webId, dropped.id, noteId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, dropped.id, noteId}));
        QCOMPARE(view.currentItemId(), dropped.id);

        QGuiApplication::clipboard()->setText(QStringLiteral("https://b.example.com/"));
        QCOMPARE(menuTexts(view, -1).constLast(), QStringLiteral("Paste Address"));
        view.pasteAddress();
        QCOMPARE(model.inboxEntries().size(), std::size_t(2));
        const QStringList ids = focusIds(model, focusId);
        QCOMPARE(ids.size(), 4);
        QCOMPARE(ids.at(0), webId);
        QCOMPARE(ids.at(1), dropped.id);
        QCOMPARE(ids.at(3), noteId);
        QCOMPARE(model.anyItem(ids.at(2))->config, urlConfig(QStringLiteral("https://b.example.com/")));
        QCOMPARE(view.currentItemId(), ids.at(2));
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
    }

    // Keep on a page that an Inbox item's page opened, or that no item
    // opened: the item goes in a new Inbox entry, right of the opener's tab
    // or at the end, and takes the temporary tab's page. Its context then
    // writes the Inbox entry.
    void focusKeepWithoutAHomeGoesToTheInbox()
    {
        model.setInboxEntry(inboxEntry());
        model.setFocusGroup(focusGroup(focusId, {webId, inboxItemId, noteId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        heavy(view.viewOf(inboxItemId))->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/kept")));
        QCOMPARE(view.temporaryCount(), 1);
        HeavyView *page = heavy(view.currentView());
        QVERIFY(page);
        page->context.setPageTitle(QStringLiteral("Kept page"));
        view.keepCurrent();

        QCOMPARE(view.temporaryCount(), 0);
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(model.inboxEntries().size(), std::size_t(2));
        const QStringList ids = focusIds(model, focusId);
        QCOMPARE(ids.size(), 4);
        const QString kept = ids.at(2);
        QCOMPARE(ids, (QStringList{webId, inboxItemId, kept, noteId}));
        QVERIFY(!model.item(kept));
        const Item *item = model.anyItem(kept);
        QVERIFY(item);
        QCOMPARE(item->config, urlConfig(QStringLiteral("https://example.com/kept")));
        QCOMPARE(item->title, QStringLiteral("Kept page"));
        QVERIFY(item->titleFromPage);
        QCOMPARE(view.viewOf(kept), page);
        QCOMPARE(tabItems(strip), ids);
        QCOMPARE(view.currentItemId(), kept);
        page->context.setPageTitle(QStringLiteral("Kept page, later"));
        QCOMPARE(model.anyItem(kept)->title, QStringLiteral("Kept page, later"));

        // Add Link from an Inbox item's page: right of it.
        heavy(view.viewOf(inboxItemId))->context.addLink(QUrl(QStringLiteral("https://example.com/link")));
        const QStringList linked = focusIds(model, focusId);
        QCOMPARE(linked.size(), 5);
        QCOMPARE(linked.at(1), inboxItemId);
        QCOMPARE(model.anyItem(linked.at(2))->config, urlConfig(QStringLiteral("https://example.com/link")));
        QCOMPARE(view.currentItemId(), kept);

        // No opener: at the end.
        model.setFocusGroup(focusGroup(otherFocusId, {}));
        TabGroupView empty(*services, otherFocusId, TabGroupView::Source::Focus);
        empty.openTemporaryTab(QUrl(QStringLiteral("https://example.com/alone")));
        QPointer<ItemView> alone = empty.currentView();
        empty.keepCurrent();
        QCOMPARE(empty.temporaryCount(), 0);
        const QStringList single = focusIds(model, otherFocusId);
        QCOMPARE(single.size(), 1);
        QCOMPARE(model.anyItem(single.at(0))->config, urlConfig(QStringLiteral("https://example.com/alone")));
        QCOMPARE(empty.viewOf(single.at(0)), alone.data());
        QCOMPARE(model.inboxEntries().size(), std::size_t(4));
    }

    // A dragged tab reorders the references, and the strip follows the model.
    void focusReorderFollowsTheModel()
    {
        model.setFocusGroup(focusGroup(focusId, {webId, noteId, pdfId}));
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        TabStrip *strip = view.strip();
        view.resize(800, 400);
        view.show();
        dragTab(strip, 0, 2);
        QCOMPARE(focusIds(model, focusId), (QStringList{noteId, pdfId, webId}));
        QCOMPARE(tabItems(strip), (QStringList{noteId, pdfId, webId}));
        dragTab(strip, 2, 0);
        QCOMPARE(focusIds(model, focusId), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));
        // The home tab group keeps its order.
        QCOMPARE(itemIds(model.tabGroup(tabGroupId)), (QStringList{webId, noteId, pdfId}));
    }

    // In a tab group, an item in a focus tab group shows a placeholder in
    // place of its view; its tab keeps its title and icon. Show in Focus asks
    // for the focus tab group at that item. Without PageOwners, the view is
    // made again when the reference goes.
    // In a tab group, an item in a focus tab group keeps its page, shown in
    // its tab, through the reference's changes (decision 0083).
    void itemInFocusKeepsItsPage()
    {
        TabGroupView view(*services, tabGroupId);
        QPointer<ItemView> web = view.viewOf(webId);
        QVERIFY(web);
        model.setFocusGroup(focusGroup(focusId, {webId}));
        QCOMPARE(view.viewOf(webId), web.data());
        QCOMPARE(viewStack(view)->currentWidget(), web.data());
        QCOMPARE(viewStack(view)->count(), 3);

        FocusGroup group = focusGroup(focusId, {webId});
        group.name = QStringLiteral("Deep work");
        model.setFocusGroup(group);
        model.setFocusGroup(focusGroup(focusId, {}));
        QCoreApplication::processEvents();
        QCOMPARE(view.viewOf(webId), web.data());
        QCOMPARE(viewStack(view)->count(), 3);

        // A tab group opened while an item is in focus makes its page.
        model.setFocusGroup(focusGroup(focusId, {noteId}));
        TabGroupView later(*services, tabGroupId);
        QVERIFY(later.viewOf(noteId));
        later.setCurrentItem(noteId);
        QCOMPARE(viewStack(later)->currentWidget(), later.viewOf(noteId));
    }

    // A focus tab group's pages are not in the view pool and do not count
    // towards it: its staged loading, started without being shown, loads
    // them all while the pool is full, and none of them is unloaded.
    void focusLoadsAllWhileThePoolIsFull()
    {
        ViewPool pool;
        pool.setLimit(1);
        PageServices local = servicesWith({nullptr, &pool, nullptr, nullptr});
        model.reset(modelData(pagesTabGroup(6)));
        auto home = std::make_unique<TabGroupView>(local, tabGroupId);
        home->resize(400, 300);
        home->show();
        QVERIFY(pool.isFull());
        loadOrder.clear();

        model.setFocusGroup(focusGroup(focusId, {pageId(3), pageId(4), pageId(5), pageId(6)}));
        TabGroupView focus(local, focusId, TabGroupView::Source::Focus);
        QVERIFY(loadOrder.isEmpty());
        focus.startLoading();
        QCOMPARE(loadOrder, (QStringList{pageUrl(3), pageUrl(4), pageUrl(5)}));
        heavy(focus.viewOf(pageId(4)))->finish();
        QCOMPARE(loadOrder.last(), pageUrl(6));
        for (int n = 3; n <= 6; ++n) {
            QVERIFY(heavy(focus.viewOf(pageId(n)))->loaded);
            QVERIFY(!pool.contains(focus.viewOf(pageId(n))));
        }
        // Shown and hidden, its pages stay out of the pool.
        focus.resize(400, 300);
        focus.show();
        focus.setCurrentItem(pageId(5));
        focus.hide();
        home->setCurrentItem(pageId(2));
        for (int n = 3; n <= 6; ++n) {
            QVERIFY(heavy(focus.viewOf(pageId(n)))->loaded);
            QVERIFY(!pool.contains(focus.viewOf(pageId(n))));
        }

        // A reference added later loads too.
        model.setItem(tabGroupId, makeItem(pageId(7), QStringLiteral("web"), QStringLiteral("Page 7"),
                                           urlConfig(pageUrl(7))));
        model.setFocusGroup(focusGroup(focusId, {pageId(3), pageId(4), pageId(5), pageId(6), pageId(7)}));
        QVERIFY(heavy(focus.viewOf(pageId(7)))->loaded);
        home.reset();
    }

    // The kinds' choices (NewItemMenu).

    void addChoiceMakesTheTabCurrent()
    {
        TabGroupView view(*services, tabGroupId);
        QVERIFY(!view.isFocus());
        view.addChoice(FakePluginKind::clockChoice());
        const QString clock = view.currentItemId();
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId, clock}));
        QCOMPARE(model.item(clock)->kind, QStringLiteral("plugin"));
        QCOMPARE(model.item(clock)->title, QStringLiteral("Clock"));
        QVERIFY(model.item(clock)->titleFromPage);

        view.addChoice(NewItemChoice{QStringLiteral("markdown"), QStringLiteral("Markdown"), QIcon(), {},
                                     QStringLiteral("Notes")});
        const QString note = view.currentItemId();
        QCOMPARE(model.item(note)->kind, QStringLiteral("markdown"));
        QCOMPARE(view.strip()->count(), 5);
    }

    // The + button's menu is filled as it opens, so a plugin offered since
    // shows; the empty strip's menu lists it too.
    void plusMenusListTheChoices()
    {
        TabGroupView view(*services, tabGroupId);
        auto *add = view.header()->findChild<QToolButton *>(QStringLiteral("addButton"));
        QVERIFY(add && add->menu());
        auto texts = [add] {
            QStringList result;
            for (const QAction *action : add->menu()->actions())
                result << action->text();
            return result;
        };
        FakePluginKind::offered = true;
        emit add->menu()->aboutToShow();
        QCOMPARE(texts(), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note"),
                                       QStringLiteral("Clock")}));
        QCOMPARE(menuTexts(view, -1).mid(0, 3), (QStringList{QStringLiteral("New Web Page"),
                                                             QStringLiteral("New Markdown Note"),
                                                             QStringLiteral("Clock")}));
        add->menu()->actions().constLast()->trigger();
        QCOMPARE(model.item(view.currentItemId())->kind, QStringLiteral("plugin"));

        FakePluginKind::offered = false;
        emit add->menu()->aboutToShow();
        QCOMPARE(texts(), (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note")}));
    }

    // A focus tab group makes web pages and notes only.
    void focusViewRefusesOtherKinds()
    {
        model.setFocusGroup(focusGroup(focusId, {webId}));
        FakePluginKind::offered = true;
        TabGroupView view(*services, focusId, TabGroupView::Source::Focus);
        QVERIFY(view.isFocus());
        const int before = view.strip()->count();
        view.addChoice(FakePluginKind::clockChoice());
        QCOMPARE(view.strip()->count(), before);
        auto *add = view.header()->findChild<QToolButton *>(QStringLiteral("addButton"));
        QVERIFY(add && add->menu());
        emit add->menu()->aboutToShow();
        QStringList texts;
        for (const QAction *action : add->menu()->actions())
            texts << action->text();
        QCOMPARE(texts, (QStringList{QStringLiteral("New Web Page"), QStringLiteral("New Markdown Note")}));
        QVERIFY(!menuTexts(view, -1).contains(QStringLiteral("Clock")));
    }

    // A view's own actions show in its tab's menu.
    void tabMenuHasTheViewsActions()
    {
        TabGroupView view(*services, tabGroupId);
        view.addChoice(FakePluginKind::clockChoice());
        const QString clock = view.currentItemId();
        auto *plugin = qobject_cast<PluginLikeView *>(view.viewOf(clock));
        QVERIFY(plugin);
        const int index = view.strip()->indexOfItem(clock);
        QVERIFY(menuTexts(view, index).contains(QStringLiteral("Inspect")));
        menuTexts(view, index, QStringLiteral("Inspect"));
        QCOMPARE(plugin->inspected, 1);
        QVERIFY(!menuTexts(view, view.strip()->indexOfItem(webId)).contains(QStringLiteral("Inspect")));
    }

    void tabListOfATabGroup()
    {
        TabGroupView view(*services, tabGroupId);
        view.addChoice(FakePluginKind::clockChoice());
        const QString clock = view.currentItemId();
        auto *plugin = qobject_cast<PluginLikeView *>(view.viewOf(clock));
        QVERIFY(plugin);
        const auto ids = [plugin] {
            QStringList result;
            const std::optional<TabList> now = plugin->context.tabList();
            if (!now)
                return result;
            for (const TabList::Entry &tab : now->tabs)
                result << tab.itemId;
            return result;
        };

        std::optional<TabList> list = plugin->context.tabList();
        QVERIFY(list);
        QCOMPARE(list->groupName, QStringLiteral("Review MR 13500"));
        QVERIFY(!list->focus);
        QCOMPARE(ids(), itemIds(model.tabGroup(tabGroupId)));
        QVERIFY(ids().contains(clock));
        QCOMPARE(list->tabs.at(0).kind, QStringLiteral("web"));
        QCOMPARE(list->tabs.at(0).title, QStringLiteral("MR !13500"));
        QCOMPARE(list->tabs.at(0).titlePrefix, QString());
        QCOMPARE(list->tabs.at(0).url, QStringLiteral("https://gitlab.com/mr/13500"));
        // A note, and an item of a kind this app does not know.
        QCOMPARE(list->tabs.at(1).url, QString());
        QCOMPARE(list->tabs.at(2).kind, QStringLiteral("pdf"));
        QCOMPARE(list->tabs.at(2).url, QString());

        // A temporary tab is not in it.
        plugin->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/temporary")));
        QCOMPARE(view.strip()->count(), 5);
        QCOMPARE(ids(), itemIds(model.tabGroup(tabGroupId)));

        // The view hears of a change, and the address loses its password.
        int before = plugin->tabListChanges;
        Item item = *model.item(webId);
        item.titlePrefix = QStringLiteral("REVIEW:");
        item.config = urlConfig(QStringLiteral("https://user:secret@gitlab.com/mr/1?a=b"));
        model.setItem(tabGroupId, item);
        QVERIFY(plugin->tabListChanges > before);
        list = plugin->context.tabList();
        QCOMPARE(list->tabs.at(0).titlePrefix, QStringLiteral("REVIEW:"));
        QCOMPARE(list->tabs.at(0).url, QStringLiteral("https://gitlab.com/mr/1?a=b"));

        // Only http and https addresses.
        item.config = urlConfig(QStringLiteral("file:///etc/hosts"));
        model.setItem(tabGroupId, item);
        QCOMPARE(plugin->context.tabList()->tabs.at(0).url, QString());

        // Removed, moved and renamed.
        before = plugin->tabListChanges;
        model.removeItem(noteId);
        QVERIFY(plugin->tabListChanges > before);
        QVERIFY(!ids().contains(noteId));
        model.moveItem(clock, tabGroupId, 0);
        QCOMPARE(ids().first(), clock);
        before = plugin->tabListChanges;
        TabGroup renamed = *model.tabGroup(tabGroupId);
        renamed.name = QStringLiteral("Renamed");
        model.setTabGroup(taskId, renamed);
        QVERIFY(plugin->tabListChanges > before);
        QCOMPARE(plugin->context.tabList()->groupName, QStringLiteral("Renamed"));
    }

    // In a focus tab group: its visible references, from any task.
    void tabListOfAFocusTabGroup()
    {
        addOtherPlaces(model);
        const QString clock = newId;
        model.setItem(tabGroupId, makeItem(clock, QStringLiteral("plugin"), QStringLiteral("Clock")));
        model.setFocusGroup(focusGroup(focusId, {farItemId, missingId, clock}));
        TabGroupView home(*services, tabGroupId);
        TabGroupView focus(*services, focusId, TabGroupView::Source::Focus);
        auto *inHome = qobject_cast<PluginLikeView *>(home.viewOf(clock));
        auto *inFocus = qobject_cast<PluginLikeView *>(focus.viewOf(clock));
        QVERIFY(inHome && inFocus);

        std::optional<TabList> list = inFocus->context.tabList();
        QVERIFY(list);
        QVERIFY(list->focus);
        QCOMPARE(list->groupName, QStringLiteral("Focus work"));
        QCOMPARE(list->tabs.size(), size_t(2));
        QCOMPARE(list->tabs.at(0).itemId, farItemId);
        QCOMPARE(list->tabs.at(0).url, QStringLiteral("https://shop.example.com/lamps"));
        QCOMPARE(list->tabs.at(1).itemId, clock);

        // Its page in its home tab group lists that one.
        list = inHome->context.tabList();
        QVERIFY(list);
        QVERIFY(!list->focus);
        QCOMPARE(list->tabs.size(), size_t(4));

        const int before = inFocus->tabListChanges;
        model.setFocusGroup(focusGroup(focusId, {clock, farItemId, webId}));
        QVERIFY(inFocus->tabListChanges > before);
        QCOMPARE(inFocus->context.tabList()->tabs.size(), size_t(3));
        QCOMPARE(inFocus->context.tabList()->tabs.at(2).itemId, webId);
    }
};

MP_WEB_TEST_MAIN(TestTabGroupView)
#include "tst_tab_group_view.moc"
