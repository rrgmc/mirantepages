// Tests InboxView on a model built by hand: the columns and their text, the
// order, selecting several entries, the selection kept across model changes,
// the three commands with their keys and their enabled state, the drag data
// of the selection, and DragData's formats with damaged data.
//
// Then the previews, with a fake web kind whose views make no pages: opened
// by a double-click, loaded at once and current, in the entry's profile,
// reused, closed with their tab, a page's new tab as another preview, the
// commands' keys that do not act in a preview, and a profile cleared or
// deleted.
#include "../support/WebTestMain.h"

#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/DragData.h"
#include "ui/EntityActions.h"
#include "ui/InboxView.h"
#include "ui/PageServices.h"
#include "web/PageUnloader.h"
#include "web/ProfileManager.h"

#include <QAction>
#include <QDateTime>
#include <QHeaderView>
#include <QLocale>
#include <QMimeData>
#include <QPointer>
#include <QStackedWidget>
#include <QTabBar>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>

#include <memory>

using namespace mirantepages;

namespace {

const QString firstId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString secondId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString thirdId = QStringLiteral("f0000000-0000-4000-8000-000000000003");
const QString newId = QStringLiteral("f0000000-0000-4000-8000-000000000004");

InboxEntry entry(const QString &id, const QString &title, const QString &url, const QString &addedAt,
                 const QString &suggestedName = {})
{
    InboxEntry entry;
    entry.id = id;
    entry.item.id = id;   // any id; the item is not looked up by it here
    entry.item.kind = QStringLiteral("web");
    entry.item.title = title;
    entry.item.config = {{QStringLiteral("url"), url}};
    entry.item.addedAt = addedAt;
    entry.suggestedName = suggestedName;
    return entry;
}

// Arrival order: second, then first, then third.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.inbox = {
        entry(firstId, QStringLiteral("MR !13500"), QStringLiteral("https://gitlab.com/mr/13500"),
              QStringLiteral("2026-12-02T10:00:00Z"), QStringLiteral("Review")),
        entry(secondId, QStringLiteral("Login bug"), QStringLiteral("https://jira.example.com/BUG-1"),
              QStringLiteral("2026-12-01T09:30:00Z")),
        entry(thirdId, QString(), QStringLiteral("https://example.com/untitled"),
              QStringLiteral("2026-12-03T18:45:00Z"), QStringLiteral("Review")),
    };
    return data;
}

QString localDateTime(const QString &iso)
{
    return QLocale().toString(QDateTime::fromString(iso, Qt::ISODate).toLocalTime(), QLocale::ShortFormat);
}

QTreeWidget *listOf(const InboxView &view) { return view.findChild<QTreeWidget *>(QStringLiteral("inboxList")); }

QAction *actionOf(const InboxView &view, const QString &name) { return view.findChild<QAction *>(name); }

QStringList rowIds(const InboxView &view)
{
    QStringList ids;
    QTreeWidget *list = listOf(view);
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        ids << list->topLevelItem(i)->data(0, Qt::UserRole).toString();
    return ids;
}

// A page that loads nothing. It records its loads and the profile its
// context gives, and has a toolbar.
class PreviewView : public ItemView {
    Q_OBJECT
public:
    explicit PreviewView(ItemContext &context)
        : context(context), bar(new QWidget(this)), url(context.config().value(QStringLiteral("url")).toString())
    {
        bar->setObjectName(QStringLiteral("previewToolbar"));
        made << this;
    }
    ~PreviewView() override { made.removeOne(this); }
    QWidget *toolbar() const override { return bar; }
    bool isHeavy() const override { return true; }
    bool isLoaded() const override { return loaded; }
    void load() override
    {
        ++loads;
        loaded = true;
        profile = context.profile();
    }
    void unload() override { loaded = false; }
    QUrl currentUrl() const override { return url; }

    static inline QList<PreviewView *> made;
    ItemContext &context;
    QWidget *bar;
    QUrl url;
    int loads = 0;
    bool loaded = false;
    QWebEngineProfile *profile = nullptr;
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
    bool acceptsUrl(const QUrl &) const override { return true; }
    QJsonObject configFromUrl(const QUrl &url) const override { return {{QStringLiteral("url"), url.toString()}}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Page"); }
    bool usesProfile() const override { return true; }
    ItemView *createView(ItemContext &context) const override { return new PreviewView(context); }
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
};

QTabBar *tabsOf(const InboxView &view) { return view.findChild<QTabBar *>(QStringLiteral("inboxTabs")); }

QWidget *currentPage(const InboxView &view)
{
    auto *pages = view.findChild<QStackedWidget *>(QStringLiteral("inboxPages"));
    return pages ? pages->currentWidget() : nullptr;
}

} // namespace

class TestInboxView : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;
    // The previews' services, with fake kinds.
    KindRegistry fakeKinds;
    QTemporaryDir dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    std::unique_ptr<PageServices> services;

private slots:
    void initTestCase()
    {
        registerKinds(kinds);
        fakeKinds.add(std::make_unique<FakeWebKind>());
        fakeKinds.add(std::make_unique<FakeNoteKind>());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, fakeKinds, nullptr);
        services = std::make_unique<PageServices>(PageServices{model, fakeKinds, *actions, *settings, {}});
    }

    void init() { model.reset(modelData()); }

    void entriesTabFirst()
    {
        InboxView view(model, kinds);
        QTabBar *tabs = tabsOf(view);
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 1);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Entries"));
        // The list's tab cannot close.
        QCOMPARE(tabs->tabButton(0, QTabBar::LeftSide), nullptr);
        QCOMPARE(tabs->tabButton(0, QTabBar::RightSide), nullptr);
        QVERIFY(currentPage(view)->isAncestorOf(listOf(view)));
        QCOMPARE(view.previewCount(), 0);
    }

    void previewWithoutServicesDoesNothing()
    {
        InboxView view(model, fakeKinds);
        view.preview(firstId);
        QCOMPARE(view.previewCount(), 0);
        QCOMPARE(tabsOf(view)->count(), 1);
    }

    void previewOpensLoadedAndCurrent()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.preview(firstId);
        QCOMPARE(view.previewCount(), 1);
        QTabBar *tabs = tabsOf(view);
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->currentIndex(), 1);
        QCOMPARE(tabs->tabText(1), QStringLiteral("MR !13500"));
        QCOMPARE(PreviewView::made.size(), 1);
        PreviewView *page = PreviewView::made.front();
        QCOMPARE(page->url, QUrl(QStringLiteral("https://gitlab.com/mr/13500")));
        QCOMPARE(page->loads, 1);
        // The page and its toolbar are shown.
        QVERIFY(currentPage(view)->isAncestorOf(page));
        QVERIFY(currentPage(view)->isAncestorOf(page->bar));
        // A temporary tab: nothing is saved.
        QCOMPARE(page->context.itemId(), QString());
        // Its page's menu does not add links: the Inbox has no tab group.
        QVERIFY(!page->context.canAddLink());

        // The list's tab shows the list again.
        tabs->setCurrentIndex(0);
        QVERIFY(currentPage(view)->isAncestorOf(listOf(view)));
    }

    void previewReusedForItsEntry()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.preview(firstId);
        view.preview(secondId);
        QCOMPARE(view.previewCount(), 2);
        QTabBar *tabs = tabsOf(view);
        QCOMPARE(tabs->currentIndex(), 2);
        view.preview(firstId);
        QCOMPARE(view.previewCount(), 2);
        QCOMPARE(tabs->currentIndex(), 1);
        QCOMPARE(PreviewView::made.size(), 2);
    }

    void doubleClickPreviews()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        QTreeWidget *list = listOf(view);
        emit list->itemDoubleClicked(list->topLevelItem(0), 0);
        QCOMPARE(view.previewCount(), 1);
        QCOMPARE(tabsOf(view)->tabText(1), QStringLiteral("Login bug"));
    }

    void entryWithoutAddressHasNoPreview()
    {
        InboxEntry note;
        note.id = newId;
        note.item.id = newId;
        note.item.kind = QStringLiteral("markdown");
        note.item.title = QStringLiteral("Groceries");
        note.item.addedAt = QStringLiteral("2026-12-04T10:00:00Z");
        model.setInboxEntry(note);
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.preview(newId);
        view.preview(QStringLiteral("f0000000-0000-4000-8000-000000000099"));
        QCOMPARE(view.previewCount(), 0);
    }

    void closeDropsPreview()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.preview(firstId);
        view.preview(secondId);
        QPointer<PreviewView> first = PreviewView::made.at(0);
        QTabBar *tabs = tabsOf(view);
        emit tabs->tabCloseRequested(1);
        QCOMPARE(view.previewCount(), 1);
        QCOMPARE(tabs->count(), 2);
        QTRY_VERIFY(first.isNull());
        // Previewed again, it opens again.
        view.preview(firstId);
        QCOMPARE(view.previewCount(), 2);
    }

    void previewsGoWithTheView()
    {
        auto *view = new InboxView(model, fakeKinds);
        view->setPageServices(services.get());
        view->preview(firstId);
        view->preview(secondId);
        QCOMPARE(PreviewView::made.size(), 2);
        delete view;
        QVERIFY(PreviewView::made.isEmpty());
    }

    void newTabFromPreviewOpensAnother()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.preview(firstId);
        view.preview(secondId);
        PreviewView *first = PreviewView::made.at(0);
        first->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/next")));
        QCOMPARE(view.previewCount(), 3);
        QTabBar *tabs = tabsOf(view);
        // Right of its opener, loaded and current.
        QCOMPARE(tabs->currentIndex(), 2);
        PreviewView *next = PreviewView::made.at(2);
        QCOMPARE(next->url, QUrl(QStringLiteral("https://example.com/next")));
        QCOMPARE(next->loads, 1);
        QVERIFY(currentPage(view)->isAncestorOf(next));

        // Its title and icon reach its tab.
        next->context.setPageTitle(QStringLiteral("Next page"));
        QCOMPARE(tabs->tabText(2), QStringLiteral("Next page"));
        QPixmap red(16, 16);
        red.fill(Qt::red);
        next->context.setPageIcon(QIcon(red));
        QVERIFY(!tabs->tabIcon(2).isNull());
    }

    void previewUsesEntryProfile()
    {
        QTemporaryDir webData;
        QVERIFY(webData.isValid());
        ProfileManager profiles(webData.path());
        profiles.setWorkspace(QStringLiteral("workspace"));
        ModelData data = modelData();
        data.workspace.profiles = {Profile{QStringLiteral("default"), QStringLiteral("Default"), {}},
                                   Profile{QStringLiteral("work"), QStringLiteral("Work"), {}}};
        data.workspace.defaultProfile = QStringLiteral("default");
        data.inbox[0].item.profile = QStringLiteral("work");
        model.reset(data);
        PageServices withProfiles{model, fakeKinds, *actions, *settings, WebServices{&profiles, nullptr, nullptr, nullptr}};
        {
            InboxView view(model, fakeKinds);
            view.setPageServices(&withProfiles);
            view.preview(firstId);
            view.preview(secondId);
            QCOMPARE(PreviewView::made.size(), 2);
            QCOMPARE(PreviewView::made.at(0)->profile, profiles.profile(QStringLiteral("work")));
            QCOMPARE(PreviewView::made.at(1)->profile, profiles.profile(QStringLiteral("default")));
            // A page's new tab stays in its opener's profile.
            PreviewView::made.at(0)->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/next")));
            QCOMPARE(PreviewView::made.at(2)->profile, profiles.profile(QStringLiteral("work")));
        }
    }

    // Clearing a profile's data unloads its previews, which load again once
    // it is cleared, if current, or when shown. Deleting it closes them.
    void previewsFollowTheirProfile()
    {
        QTemporaryDir webData;
        QVERIFY(webData.isValid());
        ProfileManager profiles(webData.path());
        profiles.setWorkspace(QStringLiteral("workspace"));
        ModelData data = modelData();
        data.workspace.profiles = {Profile{QStringLiteral("default"), QStringLiteral("Default"), {}},
                                   Profile{QStringLiteral("work"), QStringLiteral("Work"), {}}};
        data.workspace.defaultProfile = QStringLiteral("default");
        data.inbox[0].item.profile = QStringLiteral("work");
        model.reset(data);
        PageServices withProfiles{model, fakeKinds, *actions, *settings, WebServices{&profiles, nullptr, nullptr, nullptr}};
        {
            InboxView view(model, fakeKinds);
            view.setPageServices(&withProfiles);
            view.preview(firstId);    // in "work"
            view.preview(secondId);   // in "default", current
            QCOMPARE(PreviewView::made.size(), 2);
            QPointer<PreviewView> work = PreviewView::made.at(0);
            PreviewView *other = PreviewView::made.at(1);
            QTabBar *tabs = tabsOf(view);

            emit profiles.profileClearing(QStringLiteral("work"));
            QVERIFY(!work->isLoaded());
            QVERIFY(other->isLoaded());
            emit profiles.profileCleared(QStringLiteral("work"));
            QVERIFY(!work->isLoaded());
            tabs->setCurrentIndex(1);
            QVERIFY(work->isLoaded());
            QCOMPARE(work->loads, 2);

            emit profiles.profileClearing(QStringLiteral("work"));
            QVERIFY(!work->isLoaded());
            emit profiles.profileCleared(QStringLiteral("work"));
            QVERIFY(work->isLoaded());
            QCOMPARE(other->loads, 1);

            emit profiles.profileRemoved(QStringLiteral("work"));
            QCOMPARE(view.previewCount(), 1);
            QCOMPARE(tabs->count(), 2);
            QCOMPARE(tabs->tabText(1), QStringLiteral("Login bug"));
            QTRY_VERIFY(work.isNull());
            QCOMPARE(other->loads, 1);
        }
    }

    // The app stayed hidden: every preview unloads. The current one loads
    // again when the Inbox shows; the others when they are shown.
    void previewsUnloadWhileHidden()
    {
        PageUnloader unloader;
        unloader.setDelay(1);
        PageServices withUnloader{model, fakeKinds, *actions, *settings, WebServices{}};
        withUnloader.web.unloader = &unloader;
        InboxView view(model, fakeKinds);
        view.setPageServices(&withUnloader);
        view.show();
        view.preview(firstId);
        view.preview(secondId);   // current
        QCOMPARE(PreviewView::made.size(), 2);
        PreviewView *first = PreviewView::made.at(0);
        PreviewView *second = PreviewView::made.at(1);

        view.hide();
        unloader.setHidden(true);
        QTRY_VERIFY(unloader.hasUnloaded());
        QVERIFY(!first->isLoaded());
        QVERIFY(!second->isLoaded());
        // The window shows first, then the shown preview loads.
        view.show();
        QVERIFY(!second->isLoaded());
        unloader.setHidden(false);
        QVERIFY(second->isLoaded());
        QVERIFY(!first->isLoaded());
        tabsOf(view)->setCurrentIndex(1);
        QVERIFY(first->isLoaded());
    }

    // M and Delete act on the list's selection only while the focus is on
    // the list's page. In a preview they belong to the page.
    void keysDoNothingInPreviews()
    {
        InboxView view(model, fakeKinds);
        view.setPageServices(services.get());
        view.show();
        view.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        view.setSelectedIds({firstId});
        view.preview(secondId);
        QCOMPARE(PreviewView::made.size(), 1);
        PreviewView *page = PreviewView::made.front();
        page->setFocusPolicy(Qt::StrongFocus);
        page->setFocus();
        QTRY_VERIFY(page->hasFocus());

        QSignalSpy moveSpy(&view, &InboxView::moveRequested);
        QSignalSpy removeSpy(&view, &InboxView::removeRequested);
        QTest::keyClick(page, Qt::Key_M);
        QTest::keyClick(page, Qt::Key_Delete);
        QTest::keyClick(page, Qt::Key_Backspace);
        QCOMPARE(moveSpy.count(), 0);
        QCOMPARE(removeSpy.count(), 0);
        QCOMPARE(view.selectedIds(), QStringList{firstId});

        // Back on the list, they act.
        tabsOf(view)->setCurrentIndex(0);
        QTreeWidget *list = listOf(view);
        list->setFocus();
        QTRY_VERIFY(list->hasFocus());
        QTest::keyClick(list, Qt::Key_M);
        QCOMPARE(moveSpy.count(), 1);
    }

    void columns()
    {
        InboxView view(model, kinds);
        QTreeWidget *list = listOf(view);
        QVERIFY(list);
        QCOMPARE(list->columnCount(), 4);
        QTreeWidgetItem *header = list->headerItem();
        QCOMPARE(header->text(0), QStringLiteral("Title"));
        QCOMPARE(header->text(1), QStringLiteral("Address"));
        QCOMPARE(header->text(2), QStringLiteral("Arrived"));
        QCOMPARE(header->text(3), QStringLiteral("From"));
    }

    void rowsInArrivalOrder()
    {
        InboxView view(model, kinds);
        QCOMPARE(view.rowCount(), 3);
        QCOMPARE(rowIds(view), (QStringList{secondId, firstId, thirdId}));

        QTreeWidget *list = listOf(view);
        const QTreeWidgetItem *mr = list->topLevelItem(1);
        QCOMPARE(mr->text(0), QStringLiteral("MR !13500"));
        QCOMPARE(mr->text(1), QStringLiteral("https://gitlab.com/mr/13500"));
        QCOMPARE(mr->text(2), localDateTime(QStringLiteral("2026-12-02T10:00:00Z")));
        QCOMPARE(mr->toolTip(2), QStringLiteral("2026-12-02T10:00:00Z"));
        QCOMPARE(mr->text(3), QStringLiteral("Review"));
        QVERIFY(!mr->icon(0).isNull());

        // A date and a time, not only a date.
        QVERIFY(mr->text(2).contains(QLatin1Char(':')));

        QCOMPARE(list->topLevelItem(0)->text(3), QString());
        // An entry without a title shows its address, as everywhere else.
        QCOMPARE(list->topLevelItem(2)->text(0), QStringLiteral("https://example.com/untitled"));
    }

    void badDateShownAsStored()
    {
        ModelData data = modelData();
        data.inbox.front().item.addedAt = QStringLiteral("yesterday");
        model.reset(data);
        InboxView view(model, kinds);
        const int row = int(rowIds(view).indexOf(firstId));
        QCOMPARE(listOf(view)->topLevelItem(row)->text(2), QStringLiteral("yesterday"));
    }

    void severalSelectedInListOrder()
    {
        InboxView view(model, kinds);
        QCOMPARE(listOf(view)->selectionMode(), QAbstractItemView::ExtendedSelection);
        QVERIFY(view.selectedIds().isEmpty());
        view.setSelectedIds({thirdId, secondId, QStringLiteral("unknown")});
        QCOMPARE(view.selectedIds(), (QStringList{secondId, thirdId}));
        view.setSelectedIds({firstId});
        QCOMPARE(view.selectedIds(), (QStringList{firstId}));
        view.setSelectedIds({});
        QVERIFY(view.selectedIds().isEmpty());
    }

    void selectionKeptAcrossChanges()
    {
        InboxView view(model, kinds);
        view.setSelectedIds({firstId, thirdId});

        // An entry that arrives.
        model.setInboxEntry(entry(newId, QStringLiteral("New"), QStringLiteral("https://example.com/new"),
                                  QStringLiteral("2026-12-04T08:00:00Z")));
        QCOMPARE(view.rowCount(), 4);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));

        // A selected entry that changes.
        InboxEntry changed = *model.inboxEntry(firstId);
        changed.item.title = QStringLiteral("MR !13500 (merged)");
        model.setInboxEntry(changed);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));
        QCOMPARE(listOf(view)->topLevelItem(1)->text(0), QStringLiteral("MR !13500 (merged)"));

        // An entry that is not selected leaves.
        model.removeInboxEntry(secondId);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));

        // A selected entry leaves; the others stay selected.
        model.removeInboxEntry(firstId);
        QCOMPARE(view.selectedIds(), (QStringList{thirdId}));

        // A reset, as after a reload.
        ModelData data = modelData();
        model.reset(data);
        QCOMPARE(view.selectedIds(), (QStringList{thirdId}));
    }

    void commandsEnabledWithSelection()
    {
        InboxView view(model, kinds);
        const QStringList names{QStringLiteral("inboxMove"), QStringLiteral("inboxNewTabGroup"),
                                QStringLiteral("inboxDelete")};
        for (const QString &name : names) {
            QAction *action = actionOf(view, name);
            QVERIFY2(action, qPrintable(name));
            QVERIFY2(!action->isEnabled(), qPrintable(name));
        }
        view.setSelectedIds({secondId});
        for (const QString &name : names)
            QVERIFY2(actionOf(view, name)->isEnabled(), qPrintable(name));
        model.removeInboxEntry(secondId);
        for (const QString &name : names)
            QVERIFY2(!actionOf(view, name)->isEnabled(), qPrintable(name));
    }

    void commandTexts()
    {
        InboxView view(model, kinds);
        QCOMPARE(actionOf(view, QStringLiteral("inboxMove"))->text(), QStringLiteral("Move to…"));
        QCOMPARE(actionOf(view, QStringLiteral("inboxNewTabGroup"))->text(),
                 QStringLiteral("New Tab Group from Selection…"));
        QCOMPARE(actionOf(view, QStringLiteral("inboxDelete"))->text(), QStringLiteral("Delete"));
    }

    void threeSignals()
    {
        InboxView view(model, kinds);
        QSignalSpy move(&view, &InboxView::moveRequested);
        QSignalSpy newTabGroup(&view, &InboxView::newTabGroupRequested);
        QSignalSpy remove(&view, &InboxView::removeRequested);

        // Nothing selected: nothing asked.
        actionOf(view, QStringLiteral("inboxMove"))->trigger();
        QCOMPARE(move.count(), 0);

        view.setSelectedIds({thirdId, secondId});
        const QStringList expected{secondId, thirdId};
        actionOf(view, QStringLiteral("inboxMove"))->trigger();
        actionOf(view, QStringLiteral("inboxNewTabGroup"))->trigger();
        actionOf(view, QStringLiteral("inboxDelete"))->trigger();
        QCOMPARE(move.count(), 1);
        QCOMPARE(move.front().front().toStringList(), expected);
        QCOMPARE(newTabGroup.count(), 1);
        QCOMPARE(newTabGroup.front().front().toStringList(), expected);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(remove.front().front().toStringList(), expected);
    }

    void keys()
    {
        InboxView view(model, kinds);
        QAction *move = actionOf(view, QStringLiteral("inboxMove"));
        QAction *remove = actionOf(view, QStringLiteral("inboxDelete"));
        QVERIFY(move->shortcuts().contains(QKeySequence(Qt::Key_M)));
        QVERIFY(remove->shortcuts().contains(QKeySequence(Qt::Key_Delete)));
        QCOMPARE(remove->shortcuts().contains(QKeySequence(Qt::Key_Backspace)), platform::backspaceDeletes());
        QCOMPARE(move->shortcutContext(), Qt::WidgetWithChildrenShortcut);

        view.show();
        view.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        QTreeWidget *list = listOf(view);
        list->setFocus();
        view.setSelectedIds({firstId});

        QSignalSpy moveSpy(&view, &InboxView::moveRequested);
        QSignalSpy removeSpy(&view, &InboxView::removeRequested);
        QTest::keyClick(list, Qt::Key_M);
        QCOMPARE(moveSpy.count(), 1);
        QCOMPARE(moveSpy.front().front().toStringList(), QStringList{firstId});
        QTest::keyClick(list, Qt::Key_Delete);
        QCOMPARE(removeSpy.count(), 1);
        QCOMPARE(removeSpy.front().front().toStringList(), QStringList{firstId});
    }

    void dragDataOfSelection()
    {
        InboxView view(model, kinds);
        QTreeWidget *list = listOf(view);
        QVERIFY(list->dragEnabled());
        QCOMPARE(list->dragDropMode(), QAbstractItemView::DragOnly);
        QVERIFY(list->model()->mimeTypes().contains(dragdata::inboxMimeType()));

        view.setSelectedIds({thirdId, firstId});
        const QModelIndexList indexes = list->selectionModel()->selectedIndexes();
        QVERIFY(!indexes.isEmpty());
        std::unique_ptr<QMimeData> data(list->model()->mimeData(indexes));
        QVERIFY(data);
        QVERIFY(data->hasFormat(dragdata::inboxMimeType()));
        QCOMPARE(dragdata::readInbox(data.get()), (QStringList{firstId, thirdId}));
        QVERIFY(!dragdata::readRow(data.get()));
    }

    // DragData

    void dragDataTypes()
    {
        QCOMPARE(dragdata::rowMimeType(), QStringLiteral("application/x-mirantepages-row"));
        QCOMPARE(dragdata::inboxMimeType(), QStringLiteral("application/x-mirantepages-inbox"));
    }

    void inboxRoundTrip()
    {
        const QStringList ids{thirdId, firstId, secondId};
        std::unique_ptr<QMimeData> data(dragdata::makeInbox(ids));
        QVERIFY(data);
        QCOMPARE(dragdata::readInbox(data.get()), ids);
        std::unique_ptr<QMimeData> empty(dragdata::makeInbox({}));
        QVERIFY(dragdata::readInbox(empty.get()).isEmpty());
    }

    void rowRoundTrip_data()
    {
        QTest::addColumn<SidebarModel::Kind>("kind");
        QTest::newRow("group") << SidebarModel::Kind::Group;
        QTest::newRow("project") << SidebarModel::Kind::Project;
        QTest::newRow("task") << SidebarModel::Kind::Task;
        QTest::newRow("tab group") << SidebarModel::Kind::TabGroup;
        QTest::newRow("item") << SidebarModel::Kind::Item;
    }

    void rowRoundTrip()
    {
        QFETCH(SidebarModel::Kind, kind);
        std::unique_ptr<QMimeData> data(dragdata::makeRow({kind, firstId, {}}));
        QVERIFY(data);
        QVERIFY(data->hasFormat(dragdata::rowMimeType()));
        const std::optional<dragdata::Row> row = dragdata::readRow(data.get());
        QVERIFY(row);
        QCOMPARE(row->kind, kind);
        QCOMPARE(row->id, firstId);
        QVERIFY(row->more.isEmpty());
        QVERIFY(dragdata::readInbox(data.get()).isEmpty());

        // Several rows, as the selected tabs of a strip, without repeats.
        const QString second = QStringLiteral("e0000000-0000-4000-8000-0000000000a2");
        std::unique_ptr<QMimeData> several(dragdata::makeRow({kind, firstId, {second, firstId, second}}));
        const std::optional<dragdata::Row> rows = dragdata::readRow(several.get());
        QVERIFY(rows);
        QCOMPARE(rows->ids(), (QStringList{firstId, second}));
    }

    void damagedRows_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("not JSON") << QByteArray("kind=Task");
        QTest::newRow("an array") << QByteArray(R"(["Task","x"])");
        QTest::newRow("no kind") << QByteArray(R"({"id":"x"})");
        QTest::newRow("no id") << QByteArray(R"({"kind":"Task"})");
        QTest::newRow("empty id") << QByteArray(R"({"kind":"Task","id":""})");
        QTest::newRow("id not text") << QByteArray(R"({"kind":"Task","id":7})");
        QTest::newRow("unknown kind") << QByteArray(R"({"kind":"Planet","id":"x"})");
        QTest::newRow("kind as number") << QByteArray(R"({"kind":4,"id":"x"})");
        QTest::newRow("more not a list") << QByteArray(R"({"kind":"Item","id":"x","more":"y"})");
        QTest::newRow("more with an empty id") << QByteArray(R"({"kind":"Item","id":"x","more":["y",""]})");
    }

    void damagedRows()
    {
        QFETCH(QByteArray, bytes);
        QMimeData data;
        data.setData(dragdata::rowMimeType(), bytes);
        QVERIFY(!dragdata::readRow(&data));
    }

    void damagedInbox_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("not JSON") << QByteArray("a,b");
        QTest::newRow("an object") << QByteArray(R"({"ids":["a"]})");
        QTest::newRow("a number inside") << QByteArray(R"(["a",3])");
        QTest::newRow("an empty id") << QByteArray(R"(["a",""])");
    }

    void damagedInbox()
    {
        QFETCH(QByteArray, bytes);
        QMimeData data;
        data.setData(dragdata::inboxMimeType(), bytes);
        QVERIFY(dragdata::readInbox(&data).isEmpty());
    }

    void repeatedIdsOnce()
    {
        QMimeData data;
        data.setData(dragdata::inboxMimeType(), QByteArray(R"(["a","b","a"])"));
        QCOMPARE(dragdata::readInbox(&data), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    }

    void noData()
    {
        QVERIFY(!dragdata::readRow(nullptr));
        QVERIFY(dragdata::readInbox(nullptr).isEmpty());
        QMimeData text;
        text.setText(QStringLiteral("hello"));
        QVERIFY(!dragdata::readRow(&text));
        QVERIFY(dragdata::readInbox(&text).isEmpty());
    }
};

MP_WEB_TEST_MAIN(TestInboxView)
#include "tst_inbox_view.moc"
