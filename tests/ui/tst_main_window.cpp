// Tests MainWindow with the real Store on the sample workspace and the test
// workspaces: the title, the recent list, the warning bar, the open tab groups
// and their top tabs, the Inbox and Trash tabs, the device settings, and the
// commands it passes to its EntityActions: creating, moving by a sidebar drop,
// filing from the Inbox, removing with Undo, and writing pending changes.
//
// Then M3's windows: detaching a tab group and moving it back, closing a
// detached window, the open tabs saved and restored with each workspace and
// before a quit closes the windows, the views' last edits saved before the
// store writes, tab groups in the trash that do not open,
// Manage Profiles… and Settings….
//
// Then M4's extension: openInApp opens a tab group, and Settings… shows the
// extension's section.
//
// Then M5's: minimising a window or hiding the app freezes the pages, and
// showing them thaws them; View > Go To… shows the switcher over the active
// window, and a chosen entry opens its tab group. File > New Workspace…
// makes a folder a workspace with a "Default" group, opens a folder that is
// already one, and shows on the warning bar why a folder cannot be one.
#include "../support/LightKinds.h"
#include "../support/WebTestMain.h"

#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/base/HostRegistration.h"
#include "ui/ColourDot.h"
#include "ui/ConflictBar.h"
#include "ui/DestinationPicker.h"
#include "ui/DetachedWindow.h"
#include "ui/DragData.h"
#include "ui/EntityActions.h"
#include "ui/GroupDialog.h"
#include "ui/InboxView.h"
#include "ui/MainWindow.h"
#include "ui/ProfilesDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/Switcher.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "ui/TopTabBar.h"
#include "ui/TrashView.h"
#include "ui/UndoBar.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QImage>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPalette>
#include <QPointer>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUuid>
#include <QWebEnginePage>
#include <QWebEngineView>

#include <memory>

using namespace mirantepages;

namespace {

// A copy of the sample. From M2 a workspace that the window opens is written
// to, so the source tree's sample is never opened. Its path stays the same for
// the run; init() makes it a fresh copy before each test.
QTemporaryDir &sampleCopy()
{
    static QTemporaryDir dir;
    return dir;
}

void refreshSampleCopy()
{
    QDir to(sampleCopy().path());
    for (const QString &name : to.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        const QFileInfo info(to.filePath(name));
        if (info.isDir())
            QDir(info.filePath()).removeRecursively();
        else
            QFile::remove(info.filePath());
    }
    const QDir from(QStringLiteral(MP_SAMPLE_DIR));
    QDirIterator it(from.absolutePath(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString relPath = from.relativeFilePath(path);
        to.mkpath(QFileInfo(relPath).path());
        QFile::copy(path, to.filePath(relPath));
    }
}

const QString sampleDir = QFileInfo(sampleCopy().path()).canonicalFilePath();
const QString dataDir = QStringLiteral(MP_TEST_DATA_DIR);

const QString reviewId = QStringLiteral("d0000000-0000-4000-8000-000000000001");      // Review MR 13500
const QString releaseNotesId = QStringLiteral("d0000000-0000-4000-8000-000000000002");  // Release notes
const QString mockupsId = QStringLiteral("d0000000-0000-4000-8000-000000000005");       // Mockups
const QString referencesId = QStringLiteral("d0000000-0000-4000-8000-000000000006");    // References
const QString reviewTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString pipelineItemId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString workGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString redesignTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000004");   // Work / Website
const QString oldTripProjectId = QStringLiteral("b0000000-0000-4000-8000-000000000004");  // in the trash
const QString flightsTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000006");     // of Old trip
const QString holidaysTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000005");    // in the trash
const QString vectorEntryId = QStringLiteral("f0000000-0000-4000-8000-000000000001");     // a web page
const QString groceriesEntryId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString vectorUrl = QStringLiteral("https://blog.example.com/vector-search-in-postgres");
const QString workProfileId = QStringLiteral("10000000-0000-4000-8000-000000000001");

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The addresses of a tab group's items, in order.
QStringList urlsOf(const Model &model, const QString &tabGroupId)
{
    QStringList urls;
    if (const TabGroup *tabGroup = model.tabGroup(tabGroupId)) {
        for (const Item &item : tabGroup->items)
            urls << item.config.value(QStringLiteral("url")).toString();
    }
    return urls;
}

QString emptyText() { return QStringLiteral("Open a tab group from the sidebar."); }

// A note view that keeps its last typing until savePending(), as a note's
// view does during its write delay.
class PendingNoteView : public ItemView {
public:
    explicit PendingNoteView(ItemContext &context) : context(context) { made << this; }
    ~PendingNoteView() override { made.removeOne(this); }
    void savePending() override
    {
        QJsonObject config = context.config();
        config.insert(QStringLiteral("text"), pendingText());
        context.updateConfig(config);
    }
    static QString pendingText() { return QStringLiteral("Typed just before leaving"); }
    static inline QList<PendingNoteView *> made;
    ItemContext &context;
};

class PendingNoteKind : public MarkdownKind {
public:
    ItemView *createView(ItemContext &context) const override { return new PendingNoteView(context); }
};

// On the application's Quit event, closes the windows in the order given,
// as Qt may, and stops the event so that the test goes on. Installed before
// the main window, it sees the event after the window's own filter.
class QuitInOrder : public QObject {
public:
    QList<QPointer<QWidget>> windows;
    bool seen = false;
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched != QCoreApplication::instance() || event->type() != QEvent::Quit)
            return false;
        seen = true;
        for (const QPointer<QWidget> &window : std::as_const(windows)) {
            if (window)
                window->close();
        }
        return true;
    }
};

// Records the tab group views shown, by tab group id, in order.
class ShowRecorder : public QObject {
public:
    QStringList shown;
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto *view = qobject_cast<TabGroupView *>(watched))
                shown << view->tabGroupId();
        }
        return false;
    }
};

using LifecycleState = QWebEnginePage::LifecycleState;

// A shown web view in window, outside its tabs, with a loaded page: the light
// kinds make views without pages. The page is in the default profile, which
// keeps nothing on disk.
QWebEnginePage *addLoadedPage(QWidget *window)
{
    auto *view = new QWebEngineView(window);
    view->setGeometry(0, 0, 200, 100);
    view->show();
    QSignalSpy loaded(view->page(), &QWebEnginePage::loadFinished);
    view->setHtml(QStringLiteral("<p>A page</p>"));
    if (!loaded.wait(10000) || !loaded.at(0).at(0).toBool())
        return nullptr;
    return view->page();
}

} // namespace

class TestMainWindow : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<Model> model;
    std::unique_ptr<Store> store;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<KindRegistry> kinds;
    std::unique_ptr<MainWindow> window;
    QPalette originalPalette;

    QString iniFile() const { return dir->filePath(QStringLiteral("settings.ini")); }

    // The window shows the sample, read from the source tree.
    void openSample()
    {
        QVERIFY(window->openWorkspace(sampleDir));
        QCOMPARE(window->workspace(), sampleDir);
    }

    QWidget *currentPage() const
    {
        auto *pages = window->findChild<QStackedWidget *>(QStringLiteral("pages"));
        return pages ? pages->currentWidget() : nullptr;
    }

    UndoBar *undoBar() const { return window->findChild<UndoBar *>(QStringLiteral("undoBar")); }

    // A window with these services in place of the one init() made.
    void remakeWindow(const WebServices &web)
    {
        window.reset();
        window = std::make_unique<MainWindow>(*model, *store, *settings, *kinds, web);
    }

    // Answers the next dialog of type Dialog that the window runs: fill
    // changes it, then it is accepted.
    template <typename Dialog>
    void answerNext(std::function<void(Dialog &)> fill)
    {
        QTimer::singleShot(0, window.get(), [this, fill] {
            auto *dialog = window->findChild<Dialog *>();
            if (!dialog)
                return;
            fill(*dialog);
            dialog->accept();
        });
    }

    // Dialogs and confirmations answered without a person: the group dialog
    // gets name, the destination picker chooses destination, and every
    // question is answered yes.
    void answerDialogs(const QString &name, const QString &destination = {})
    {
        EntityActions *actions = window->entityActions();
        QVERIFY(actions);
        actions->setExec([name, destination](QDialog &dialog) {
            if (auto *group = qobject_cast<GroupDialog *>(&dialog)) {
                group->setName(name);
                return true;
            }
            if (auto *picker = qobject_cast<DestinationPicker *>(&dialog)) {
                picker->choose(destination);
                return true;
            }
            return false;
        });
        actions->setConfirm([](const QString &) { return true; });
        actions->setModifiers([] { return Qt::KeyboardModifiers(); });
    }

private slots:
    void initTestCase() { originalPalette = QApplication::palette(); }

    void init()
    {
        refreshSampleCopy();
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        model = std::make_unique<Model>();
        store = std::make_unique<Store>(*model);
        settings = std::make_unique<DeviceSettings>(iniFile());
        kinds = std::make_unique<KindRegistry>();
        // Views without pages: the sample's pages are on the network.
        registerLightKinds(*kinds);
        window = std::make_unique<MainWindow>(*model, *store, *settings, *kinds);
    }

    void cleanup()
    {
        window.reset();
        kinds.reset();
        settings.reset();
        store.reset();
        model.reset();
        dir.reset();
        // Restored here, so a failed test does not leave its palette behind.
        QApplication::setPalette(originalPalette);
        // setTrayPresent(true) turns this off.
        QApplication::setQuitOnLastWindowClosed(true);
    }

    void startsEmpty()
    {
        QCOMPARE(window->windowTitle(), QStringLiteral("Mirante Pages"));
        QCOMPARE(window->workspace(), QString());
        QVERIFY(window->openTabs().isEmpty());
        QCOMPARE(window->currentTab(), QString());
        QCOMPARE(window->warningText(), QString());
        QVERIFY(window->sidebar());
        QVERIFY(window->topTabBar());
        auto *label = qobject_cast<QLabel *>(currentPage());
        QVERIFY(label);
        QCOMPARE(label->text(), emptyText());
    }

    void openSampleSetsTitleAndRecentList()
    {
        openSample();
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace - Mirante Pages"));
        QCOMPARE(settings->lastWorkspace(), sampleDir);
        QCOMPARE(settings->recentWorkspaces(), QStringList{sampleDir});
        QCOMPARE(window->warningText(), QString());
        QCOMPARE(store->dir(), sampleDir);
    }

    // Needs the Sidebar of task T6.
    void openSampleFillsSidebar()
    {
        openSample();
        SidebarModel *sidebarModel = window->sidebar()->model();
        QVERIFY(sidebarModel);
        // The Inbox, the Trash, since the sample has trashed entries, Work and
        // Personal.
        QCOMPARE(sidebarModel->rowCount(), 4);
    }

    void openThroughWorkspaceFile()
    {
        QVERIFY(window->openWorkspace(sampleDir + QStringLiteral("/workspace.mirantepages")));
        QCOMPARE(window->workspace(), sampleDir);
        QCOMPARE(settings->recentWorkspaces(), QStringList{sampleDir});
    }

    void openSampleWorkspace()
    {
        settings->setLastWorkspace(sampleDir);
        window->openSampleWorkspace();
        QCOMPARE(window->workspace(), QStringLiteral(":/sample"));
        // The compiled-in sample is read-only, and the title says so.
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace (read-only) - Mirante Pages"));
        // The compiled-in sample is not a recent folder, and the next start
        // opens it again.
        QVERIFY(settings->recentWorkspaces().isEmpty());
        QCOMPARE(settings->lastWorkspace(), QString());
        QVERIFY(model->tabGroup(reviewId));
    }

    void recentListMostRecentFirst()
    {
        openSample();
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        const QString problems = QDir(dataDir + QStringLiteral("/problems")).absolutePath();
        QCOMPARE(settings->recentWorkspaces(), (QStringList{problems, sampleDir}));
        QCOMPARE(settings->lastWorkspace(), problems);
    }

    void refusedFolderKeepsWorkspace()
    {
        openSample();
        window->openTabGroup(reviewId);
        const QString title = window->windowTitle();
        for (const QString &name : {QStringLiteral("not-a-workspace"), QStringLiteral("newer")}) {
            QVERIFY(!window->openWorkspace(dataDir + QLatin1Char('/') + name));
            QVERIFY2(window->warningText().contains(QDir::toNativeSeparators(dataDir + QLatin1Char('/') + name)),
                     qPrintable(window->warningText()));
            QCOMPARE(window->workspace(), sampleDir);
            QCOMPARE(window->windowTitle(), title);
            QVERIFY(model->tabGroup(reviewId));
            QCOMPARE(window->openTabs(), QStringList{reviewId});
            QCOMPARE(settings->recentWorkspaces(), QStringList{sampleDir});
            QCOMPARE(settings->lastWorkspace(), sampleDir);
        }
    }

    void refusedFolderWithNothingOpen()
    {
        QTemporaryDir empty;
        QVERIFY(!window->openWorkspace(empty.path()));
        QVERIFY(!window->warningText().isEmpty());
        QCOMPARE(window->workspace(), QString());
        QCOMPARE(window->windowTitle(), QStringLiteral("Mirante Pages"));
        QVERIFY(settings->recentWorkspaces().isEmpty());
    }

    void startOpensRequestedWorkspace()
    {
        window->openStartWorkspace(dataDir + QStringLiteral("/problems"));
        QCOMPARE(window->workspace(), QDir(dataDir + QStringLiteral("/problems")).absolutePath());
    }

    void startOpensLastWorkspace()
    {
        const QString problems = QDir(dataDir + QStringLiteral("/problems")).absolutePath();
        settings->setLastWorkspace(problems);
        window->openStartWorkspace();
        QCOMPARE(window->workspace(), problems);
    }

    void startWithoutLastOpensSample()
    {
        settings->setLastWorkspace(dir->filePath(QStringLiteral("gone")));
        window->openStartWorkspace();
        QCOMPARE(window->workspace(), QStringLiteral(":/sample"));
        QCOMPARE(window->warningText(), QString());
    }

    // A refused start workspace opens the sample and keeps the refusal shown.
    void refusedStartOpensSample_data()
    {
        QTest::addColumn<QString>("folder");
        QTest::addColumn<bool>("asLast");
        QTest::newRow("newer") << dataDir + QStringLiteral("/newer") << false;
        QTest::newRow("newer as last") << dataDir + QStringLiteral("/newer") << true;
        QTest::newRow("missing") << QDir(dataDir).filePath(QStringLiteral("missing")) << false;
    }

    void refusedStartOpensSample()
    {
        QFETCH(QString, folder);
        QFETCH(bool, asLast);
        if (asLast)
            settings->setLastWorkspace(folder);
        window->openStartWorkspace(asLast ? QString() : folder);
        QCOMPARE(window->workspace(), QStringLiteral(":/sample"));
        QVERIFY(model->tabGroup(reviewId));
        QVERIFY2(window->warningText().contains(QDir::toNativeSeparators(folder)), qPrintable(window->warningText()));
        QCOMPARE(settings->lastWorkspace(), asLast ? folder : QString());
    }

    void missingRecentFolderLeavesList()
    {
        const QString missing = dir->filePath(QStringLiteral("gone"));
        settings->addRecentWorkspace(sampleDir);
        settings->addRecentWorkspace(missing);
        QVERIFY(!window->openWorkspace(missing));
        QCOMPARE(settings->recentWorkspaces(), QStringList{sampleDir});
        QVERIFY2(window->warningText().contains(QDir::toNativeSeparators(missing)),
                 qPrintable(window->warningText()));
    }

    void loadProblemsShowWarning()
    {
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QCOMPARE(window->workspace(), QDir(dataDir + QStringLiteral("/problems")).absolutePath());
        const std::vector<LoadProblem> &problems = store->lastResult().problems;
        QVERIFY(problems.size() > 1);
        const QString expected = QStringLiteral("%1 files could not be read or saved. The first is %2: %3")
                                     .arg(QString::number(problems.size()), problems.front().file,
                                          problems.front().message);
        QCOMPARE(window->warningText(), expected);

        // A workspace without problems hides the bar.
        openSample();
        QCOMPARE(window->warningText(), QString());
    }

    // From M3 each workspace brings back its own open tabs, so another
    // workspace is opened here.
    void openingWorkspaceClosesTabs()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openInbox();
        QPointer<TabGroupView> view = window->tabGroupView(reviewId);
        QVERIFY(view);
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QVERIFY(window->openTabs().isEmpty());
        QCOMPARE(window->tabGroupView(reviewId), nullptr);
        QTRY_VERIFY(view.isNull());
        QCOMPARE(qobject_cast<QLabel *>(currentPage())->text(), emptyText());
    }

    void openTabGroupAfterCurrent()
    {
        openSample();
        window->openTabGroup(reviewId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(currentPage(), window->tabGroupView(reviewId));

        window->openTabGroup(releaseNotesId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), releaseNotesId);
        QCOMPARE(currentPage(), window->tabGroupView(releaseNotesId));

        // After the current tab, not at the end.
        window->topTabBar()->setCurrentIndex(0);
        QCOMPARE(currentPage(), window->tabGroupView(reviewId));
        window->openTabGroup(mockupsId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, mockupsId, releaseNotesId}));
        QCOMPARE(window->currentTab(), mockupsId);
        QCOMPARE(currentPage(), window->tabGroupView(mockupsId));
    }

    void openAgainOnlySelects()
    {
        openSample();
        window->openTabGroup(reviewId);
        TabGroupView *view = window->tabGroupView(reviewId);
        window->openTabGroup(releaseNotesId);
        window->openTabGroup(reviewId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId), view);

        // At the item given.
        window->openTabGroup(releaseNotesId);
        window->openTabGroup(reviewId, pipelineItemId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(view->currentItemId(), pipelineItemId);
    }

    void openAtItem()
    {
        openSample();
        window->openTabGroup(reviewId, pipelineItemId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);
        QCOMPARE(window->tabGroupView(reviewId)->strip()->currentIndex(), 1);
    }

    void unknownTabGroupOpensNothing()
    {
        openSample();
        window->openTabGroup(QStringLiteral("d0000000-0000-4000-8000-000000000099"));
        QVERIFY(window->openTabs().isEmpty());
    }

    void sidebarRequestsOpen()
    {
        openSample();
        emit window->sidebar()->tabGroupOpenRequested(reviewId, pipelineItemId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);
        emit window->sidebar()->inboxOpenRequested();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kInboxId}));
        QCOMPARE(window->currentTab(), kInboxId);
    }

    void topTabShowsDotNameAndPath()
    {
        openSample();
        window->openTabGroup(reviewId);
        TopTabBar *bar = window->topTabBar();
        QCOMPARE(bar->count(), 1);
        QCOMPARE(bar->idAt(0), reviewId);
        QCOMPARE(bar->indexOfTab(reviewId), 0);
        QCOMPARE(bar->indexOfTab(QStringLiteral("nope")), -1);
        QCOMPARE(bar->tabText(0), QStringLiteral("Review MR 13500"));
        QVERIFY(isColourDot(bar->tabIcon(0)));
        QCOMPARE(bar->tabToolTip(0), QStringLiteral("Work / Backend / Release 2.4"));
        QVERIFY(bar->tabsClosable());
        QVERIFY(bar->isMovable());
        QVERIFY(!bar->drawBase());
        QVERIFY(!bar->expanding());
    }

    void topTabFollowsTabGroup()
    {
        openSample();
        window->openTabGroup(reviewId);
        TabGroup renamed = *model->tabGroup(reviewId);
        renamed.name = QStringLiteral("Review MR 13501");
        renamed.colour = QStringLiteral("red");
        model->setTabGroup(reviewTaskId, renamed);
        QCOMPARE(window->topTabBar()->tabText(0), QStringLiteral("Review MR 13501"));
        QVERIFY(isColourDot(window->topTabBar()->tabIcon(0)));

        Task task = *model->task(reviewTaskId);
        task.title = QStringLiteral("Release 2.5");
        model->setTask(task);
        QCOMPARE(window->topTabBar()->tabToolTip(0), QStringLiteral("Work / Backend / Release 2.5"));
    }

    void closeTabDropsView()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QPointer<TabGroupView> view = window->tabGroupView(releaseNotesId);
        window->closeTab(releaseNotesId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->tabGroupView(releaseNotesId), nullptr);
        QTRY_VERIFY(view.isNull());
        QCOMPARE(currentPage(), window->tabGroupView(reviewId));
        // Nothing in the workspace changes.
        QVERIFY(model->tabGroup(releaseNotesId));

        window->closeTab(reviewId);
        QVERIFY(window->openTabs().isEmpty());
        QCOMPARE(qobject_cast<QLabel *>(currentPage())->text(), emptyText());
        // An id that is not open changes nothing.
        window->closeTab(reviewId);
    }

    void closeButtonAndMiddleClickClose()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->openTabGroup(mockupsId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        TopTabBar *bar = window->topTabBar();

        // The close button asks through tabCloseRequested.
        emit bar->tabCloseRequested(bar->indexOfTab(releaseNotesId));
        QCOMPARE(window->openTabs(), (QStringList{reviewId, mockupsId}));

        QTest::mouseClick(bar, Qt::MiddleButton, {}, bar->tabRect(bar->indexOfTab(reviewId)).center());
        QCOMPARE(window->openTabs(), QStringList{mockupsId});
        QCOMPARE(window->currentTab(), mockupsId);
    }

    void tabPressedOnLeftClick()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        TopTabBar *bar = window->topTabBar();
        QSignalSpy spy(bar, &TopTabBar::tabPressed);
        QTest::mouseClick(bar, Qt::LeftButton, {}, bar->tabRect(0).center());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 0);
        QCOMPARE(window->currentTab(), reviewId);
    }

    void removedTabGroupClosesTab()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QPointer<TabGroupView> view = window->tabGroupView(releaseNotesId);
        Task task = *model->task(reviewTaskId);
        task.tabGroups.erase(task.tabGroups.begin() + 1);
        model->setTask(task);
        // Closed on the next turn of the event loop, if still gone.
        QTRY_COMPARE(window->openTabs(), QStringList{reviewId});
        QTRY_VERIFY(view.isNull());

        model->removeTask(reviewTaskId);
        QTRY_VERIFY(window->openTabs().isEmpty());
    }

    void inboxTab()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openInbox();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kInboxId}));
        QCOMPARE(window->currentTab(), kInboxId);
        TopTabBar *bar = window->topTabBar();
        const int index = bar->indexOfTab(kInboxId);
        QCOMPARE(bar->tabText(index), QStringLiteral("Inbox"));
        QVERIFY(!bar->tabIcon(index).isNull());
        QVERIFY(!isColourDot(bar->tabIcon(index)));
        QCOMPARE(window->tabGroupView(kInboxId), nullptr);

        auto *inbox = qobject_cast<InboxView *>(currentPage());
        QVERIFY(inbox);
        QCOMPARE(inbox->rowCount(), 2);
        auto *list = inbox->findChild<QTreeWidget *>();
        QVERIFY(list);
        // By the date added: the web page first.
        QTreeWidgetItem *web = list->topLevelItem(0);
        QCOMPARE(web->text(0), QStringLiteral("Vector search in Postgres"));
        QCOMPARE(web->text(1), QStringLiteral("https://blog.example.com/vector-search-in-postgres"));
        QCOMPARE(web->text(2), QLocale().toString(QDateTime::fromString(QStringLiteral("2026-12-05T08:15:00Z"),
                                                                         Qt::ISODate)
                                                       .toLocalTime(),
                                                   QLocale::ShortFormat));
        QCOMPARE(web->text(3), QStringLiteral("Research"));
        QTreeWidgetItem *note = list->topLevelItem(1);
        QCOMPARE(note->text(0), QStringLiteral("Groceries"));
        QCOMPARE(note->text(1), QString());
        QCOMPARE(note->text(3), QString());

        // Opening it again only selects it.
        bar->setCurrentIndex(0);
        window->openInbox();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kInboxId}));
        QCOMPARE(window->currentTab(), kInboxId);

        // It follows the model.
        model->removeInboxEntry(QStringLiteral("f0000000-0000-4000-8000-000000000002"));
        QCOMPARE(inbox->rowCount(), 1);

        window->closeTab(kInboxId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
    }

    void unknownKindPlaceholder()
    {
        openSample();
        window->openTabGroup(referencesId, QStringLiteral("e0000000-0000-4000-8000-000000000009"));
        QWidget *view = window->tabGroupView(referencesId)->viewOf(QStringLiteral("e0000000-0000-4000-8000-000000000009"));
        QVERIFY(view);
        auto *kind = view->findChild<QLabel *>(QStringLiteral("kind"));
        QVERIFY(kind);
        QCOMPARE(kind->text(),
                 QStringLiteral("This item is of the kind 'pdf', which this version of Mirante Pages cannot show."));
    }

    void geometrySavedAtCloseAndRestored()
    {
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        // Inside the offscreen screen, 800 by 600, which restoreGeometry() keeps it to.
        window->resize(760, 500);
        QTRY_COMPARE(window->size(), QSize(760, 500));
        window->close();
        QVERIFY(!settings->windowGeometry().isEmpty());
        QVERIFY(!settings->splitterState().isEmpty());

        MainWindow again(*model, *store, *settings, *kinds);
        QCOMPARE(again.size(), QSize(760, 500));
    }

    // View > Sidebar (Ctrl+B) and the sidebar's « button hide the sidebar; a
    // » button before the top tabs, or the action again, shows it. Whether it
    // shows is kept at close, with the width it had.
    void sidebarHidesAndShows()
    {
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto *action = window->findChild<QAction *>(QStringLiteral("showSidebar"));
        QVERIFY(action);
        QCOMPARE(action->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_B));
        auto *showButton = window->findChild<QToolButton *>(QStringLiteral("showSidebarButton"));
        QVERIFY(showButton);
        QVERIFY(action->isChecked());
        QVERIFY(window->sidebar()->isVisible());
        QVERIFY(!showButton->isVisible());
        const int width = window->sidebar()->width();

        action->trigger();
        QVERIFY(!window->sidebar()->isVisible());
        QVERIFY(showButton->isVisible());
        showButton->click();
        QVERIFY(window->sidebar()->isVisible());
        QVERIFY(action->isChecked());
        QVERIFY(!showButton->isVisible());

        window->sidebar()->findChild<QToolButton *>(QStringLiteral("hideSidebar"))->click();
        QVERIFY(!window->sidebar()->isVisible());
        QVERIFY(!action->isChecked());
        window->close();
        QVERIFY(!settings->sidebarShown());

        MainWindow again(*model, *store, *settings, *kinds);
        again.show();
        QVERIFY(QTest::qWaitForWindowExposed(&again));
        QVERIFY(!again.sidebar()->isVisible());
        QVERIFY(again.findChild<QToolButton *>(QStringLiteral("showSidebarButton"))->isVisible());
        again.findChild<QAction *>(QStringLiteral("showSidebar"))->trigger();
        QVERIFY(again.sidebar()->isVisible());
        QCOMPARE(again.sidebar()->width(), width);
        again.close();
        QVERIFY(settings->sidebarShown());
    }

    // Needs the Sidebar of task T6.
    void sidebarStateFollowsWorkspace()
    {
        openSample();
        window->sidebar()->setShowClosedTasks(true);
        const QString problems = dataDir + QStringLiteral("/problems");
        QVERIFY(window->openWorkspace(problems));
        QVERIFY(settings->sidebarState(sampleDir).showClosedTasks);
        QVERIFY(!window->sidebar()->showClosedTasks());
        QVERIFY(window->openWorkspace(sampleDir));
        QVERIFY(window->sidebar()->showClosedTasks());
        auto *action = window->findChild<QAction *>(QStringLiteral("showClosedTasks"));
        QVERIFY(action);
        QVERIFY(action->isChecked());

        // Saved at quit too.
        window->sidebar()->setShowClosedTasks(false);
        window->close();
        QVERIFY(!settings->sidebarState(sampleDir).showClosedTasks);
    }

    // Needs the Sidebar of task T6.
    void showClosedTasksActionFollowsSidebar()
    {
        openSample();
        auto *action = window->findChild<QAction *>(QStringLiteral("showClosedTasks"));
        QVERIFY(action);
        QVERIFY(action->isCheckable());
        QVERIFY(!action->isChecked());
        action->trigger();
        QVERIFY(window->sidebar()->showClosedTasks());
        window->sidebar()->setShowClosedTasks(false);
        QVERIFY(!action->isChecked());
    }

    void readOnlyOnlyForTheSample()
    {
        window->openSampleWorkspace();
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace (read-only) - Mirante Pages"));
        openSample();
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace - Mirante Pages"));
    }

    void newGroupCommandRevealsRow()
    {
        auto *action = window->findChild<QAction *>(QStringLiteral("newGroup"));
        QVERIFY(action);
        QCOMPARE(action->text(), QStringLiteral("New &Group…"));
        QVERIFY(!action->isEnabled());
        openSample();
        QVERIFY(action->isEnabled());
        answerDialogs(QStringLiteral("Errands"));
        action->trigger();
        const Group *created = nullptr;
        for (const Group *group : model->groups()) {
            if (group->name == QStringLiteral("Errands"))
                created = group;
        }
        QVERIFY(created);
        QCOMPARE(window->sidebar()->currentKind(), SidebarModel::Kind::Group);
        QCOMPARE(window->sidebar()->currentId(), created->id);
    }

    void createRevealsRow()
    {
        openSample();
        answerDialogs(QString());
        // A note needs no dialog. Its tab group starts collapsed in the
        // sidebar, so revealing it expands the tab group.
        const QString noteId = window->entityActions()->newItem(releaseNotesId, QStringLiteral("markdown"));
        QVERIFY(!noteId.isEmpty());
        QCOMPARE(window->sidebar()->currentKind(), SidebarModel::Kind::Item);
        QCOMPARE(window->sidebar()->currentId(), noteId);
    }

    void editRequestRunsDialog()
    {
        openSample();
        answerDialogs(QStringLiteral("Office"));
        emit window->sidebar()->editRequested(SidebarModel::Kind::Group, workGroupId);
        QCOMPARE(model->group(workGroupId)->name, QStringLiteral("Office"));
    }

    void sidebarDropMovesTabGroup()
    {
        openSample();
        window->openTabGroup(reviewId, pipelineItemId);
        TabGroupView *view = window->tabGroupView(reviewId);
        SidebarModel *sidebarModel = window->sidebar()->model();
        const std::unique_ptr<QMimeData> mime(dragdata::makeRow({SidebarModel::Kind::TabGroup, reviewId, {}}));
        const QModelIndex redesign = sidebarModel->indexOf(redesignTaskId);
        QVERIFY(redesign.isValid());
        QVERIFY(sidebarModel->canDropMimeData(mime.get(), Qt::MoveAction, -1, 0, redesign));
        sidebarModel->dropMimeData(mime.get(), Qt::MoveAction, -1, 0, redesign);

        QCOMPARE(model->taskOfTabGroup(reviewId)->id, redesignTaskId);
        // The open tab group keeps its view and its current tab.
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->tabGroupView(reviewId), view);
        QCOMPARE(view->currentItemId(), pipelineItemId);
        QCOMPARE(window->topTabBar()->tabToolTip(0), QStringLiteral("Work / Website / Redesign"));
    }

    void inboxDropFilesEntries()
    {
        openSample();
        SidebarModel *sidebarModel = window->sidebar()->model();
        const std::unique_ptr<QMimeData> mime(dragdata::makeInbox({vectorEntryId}));
        const QModelIndex mockups = sidebarModel->indexOf(mockupsId);
        QVERIFY(mockups.isValid());
        QVERIFY(sidebarModel->canDropMimeData(mime.get(), Qt::MoveAction, -1, 0, mockups));
        sidebarModel->dropMimeData(mime.get(), Qt::MoveAction, -1, 0, mockups);
        QCOMPARE(model->inboxEntry(vectorEntryId), nullptr);
        QCOMPARE(urlsOf(*model, mockupsId).last(), vectorUrl);
    }

    void inboxMoveToFilesEntries()
    {
        openSample();
        window->openInbox();
        auto *inbox = qobject_cast<InboxView *>(currentPage());
        QVERIFY(inbox);
        answerDialogs(QString(), releaseNotesId);
        inbox->setSelectedIds({vectorEntryId});
        emit inbox->moveRequested(inbox->selectedIds());
        QCOMPARE(model->inboxEntry(vectorEntryId), nullptr);
        QVERIFY(model->inboxEntry(groceriesEntryId));
        QCOMPARE(urlsOf(*model, releaseNotesId).last(), vectorUrl);
        QCOMPARE(inbox->rowCount(), 1);
        // Recorded as a recent destination of this workspace.
        QCOMPARE(settings->recentDestinations(sampleDir).value(0), releaseNotesId);
    }

    void inboxDeleteOffersUndo()
    {
        openSample();
        window->openInbox();
        auto *inbox = qobject_cast<InboxView *>(currentPage());
        QVERIFY(inbox);
        UndoBar *bar = undoBar();
        QVERIFY(bar);
        QVERIFY(bar->isHidden());
        emit inbox->removeRequested({vectorEntryId, groceriesEntryId});
        QCOMPARE(inbox->rowCount(), 0);
        QVERIFY(!bar->isHidden());
        QCOMPARE(bar->text(), QStringLiteral("Removed 2 entries."));
        emit bar->undoRequested();
        QVERIFY(model->inboxEntry(vectorEntryId));
        QVERIFY(model->inboxEntry(groceriesEntryId));
        QCOMPARE(inbox->rowCount(), 2);
    }

    void removeRowOffersUndo()
    {
        openSample();
        window->openTabGroup(releaseNotesId);
        answerDialogs(QString());
        emit window->sidebar()->removeRequested(SidebarModel::Kind::TabGroup, releaseNotesId);
        QCOMPARE(model->tabGroup(releaseNotesId), nullptr);
        QTRY_VERIFY(window->openTabs().isEmpty());
        UndoBar *bar = undoBar();
        QVERIFY(!bar->isHidden());
        QCOMPARE(bar->text(), QStringLiteral("Removed 'Release notes'."));
        emit bar->undoRequested();
        QVERIFY(model->tabGroup(releaseNotesId));
        QCOMPARE(model->taskOfTabGroup(releaseNotesId)->id, reviewTaskId);

        // Opening another workspace hides the bar.
        emit window->sidebar()->removeRequested(SidebarModel::Kind::TabGroup, releaseNotesId);
        QVERIFY(!bar->isHidden());
        openSample();
        QVERIFY(bar->isHidden());
    }

    void trashTab()
    {
        openSample();
        window->openTabGroup(reviewId);
        emit window->sidebar()->trashOpenRequested();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kTrashId}));
        QCOMPARE(window->currentTab(), kTrashId);
        TopTabBar *bar = window->topTabBar();
        const int index = bar->indexOfTab(kTrashId);
        QCOMPARE(bar->tabText(index), QStringLiteral("Trash"));
        QVERIFY(!bar->tabIcon(index).isNull());
        QVERIFY(!isColourDot(bar->tabIcon(index)));
        QCOMPARE(window->tabGroupView(kTrashId), nullptr);
        auto *trash = qobject_cast<TrashView *>(currentPage());
        QVERIFY(trash);
        // The trashed project with its task, then the trashed task.
        QCOMPARE(trash->shownIds(), (QStringList{oldTripProjectId, flightsTaskId, holidaysTaskId}));

        // Opening it again only selects it.
        bar->setCurrentIndex(0);
        window->openTrash();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kTrashId}));
        QCOMPARE(window->currentTab(), kTrashId);

        window->closeTab(kTrashId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
    }

    void trashedTaskClosesItsTabGroups()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(mockupsId);
        window->openTrash();
        answerDialogs(QString());
        // Delete on a task row moves it to the trash without a question.
        window->entityActions()->setConfirm([](const QString &) { return false; });
        emit window->sidebar()->removeRequested(SidebarModel::Kind::Task, redesignTaskId);
        QVERIFY(model->taskInTrash(redesignTaskId));
        QVERIFY(model->tabGroup(mockupsId));
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kTrashId}));
        auto *trash = qobject_cast<TrashView *>(window->findChild<TrashView *>());
        QVERIFY(trash);
        QVERIFY(trash->shownIds().contains(redesignTaskId));
    }

    void flushOnClose()
    {
        openSample();
        store->setWriteDelay(60000);
        Group work = *model->group(workGroupId);
        work.name = QStringLiteral("Office");
        model->setGroup(work);
        const QString file = sampleDir + QStringLiteral("/groups/") + workGroupId + QStringLiteral(".json");
        QVERIFY(!readFile(file).contains("Office"));
        QStringList questions;
        window->setConfirm([&questions](const QString &question) {
            questions << question;
            return false;
        });
        QVERIFY(window->close());
        QVERIFY(readFile(file).contains("Office"));
        // Everything was saved: no question.
        QVERIFY(questions.isEmpty());
    }

    // Writes that fail, here into a folder that cannot be written to, leave
    // unsaved changes: closing asks first, and No keeps the window open.
    void unsavedChangesAskBeforeClosing()
    {
        openSample();
        store->setWriteDelay(60000);
        // A folder in the group file's place makes its write fail on every
        // system; Windows ignores a read-only folder.
        const QString file = sampleDir + QStringLiteral("/groups/") + workGroupId + QStringLiteral(".json");
        QVERIFY(QFile::remove(file));
        QVERIFY(QDir().mkpath(file));
        Group work = *model->group(workGroupId);
        work.name = QStringLiteral("Office");
        model->setGroup(work);

        QStringList questions;
        bool answer = false;
        window->setConfirm([&questions, &answer](const QString &question) {
            questions << question;
            return answer;
        });
        window->show();
        const bool closed = window->close();
        const bool visible = window->isVisible();
        answer = true;
        const bool closedLater = window->close();

        QVERIFY(!closed);
        QVERIFY(visible);
        QVERIFY(closedLater);
        QVERIFY(!window->isVisible());
        QCOMPARE(questions, QStringList(2, QStringLiteral("Some changes could not be saved. Quit anyway?")));
    }

    void unsavedChangesAskBeforeOpeningAnother()
    {
        openSample();
        store->setWriteDelay(60000);
        // A folder in the group file's place makes its write fail.
        const QString file = sampleDir + QStringLiteral("/groups/") + workGroupId + QStringLiteral(".json");
        QVERIFY(QFile::remove(file));
        QVERIFY(QDir().mkpath(file));
        Group work = *model->group(workGroupId);
        work.name = QStringLiteral("Office");
        model->setGroup(work);

        QStringList questions;
        bool answer = false;
        window->setConfirm([&questions, &answer](const QString &question) {
            questions << question;
            return answer;
        });
        QVERIFY(!window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QCOMPARE(window->workspace(), sampleDir);
        answer = true;
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QCOMPARE(questions,
                 QStringList(2, QStringLiteral("Some changes could not be saved. Open the other workspace anyway?")));
    }

    void flushBeforeOpeningAnother()
    {
        openSample();
        store->setWriteDelay(60000);
        Group work = *model->group(workGroupId);
        work.name = QStringLiteral("Office");
        model->setGroup(work);
        const QString file = sampleDir + QStringLiteral("/groups/") + workGroupId + QStringLiteral(".json");
        QVERIFY(!readFile(file).contains("Office"));
        window->openSampleWorkspace();
        QVERIFY(readFile(file).contains("Office"));
    }

    void warningFollowsProblems()
    {
        openSample();
        store->setReloadDelay(0);
        QCOMPARE(window->warningText(), QString());
        const QString bad = sampleDir + QStringLiteral("/tasks/c0000000-0000-4000-8000-000000000099.json");
        {
            QFile file(bad);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("{ not json");
        }
        QTRY_VERIFY2(window->warningText().contains(QStringLiteral("c0000000-0000-4000-8000-000000000099.json")),
                     qPrintable(window->warningText()));
        QVERIFY(QFile::remove(bad));
        QTRY_COMPARE(window->warningText(), QString());
    }

    void conflictBarHiddenWithoutConflicts()
    {
        openSample();
        auto *bar = window->findChild<ConflictBar *>(QStringLiteral("conflictBar"));
        QVERIFY(bar);
        QVERIFY(bar->isHidden());
        QCOMPARE(bar->lineCount(), 0);
    }

    // With a tray and the choice on, closing hides the app with its detached
    // window and keeps them; bringing it to the front shows both again.
    void closeHidesToTray()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        QVERIFY(detached->isVisible());
        settings->setCloseToTray(true);
        window->setTrayPresent(true);
        QVERIFY(!QApplication::quitOnLastWindowClosed());

        window->close();
        QVERIFY(!window->isVisible());
        QVERIFY(window->isInTray());
        QVERIFY(detached);
        QVERIFY(!detached->isVisible());
        QCOMPARE(window->detachedWindows(), QList<DetachedWindow *>{detached.data()});
        // Saved on hiding, in case the app ends while hidden.
        QVERIFY(!settings->windowGeometry().isEmpty());
        QCOMPARE(settings->openTabs(sampleDir).detached.size(), size_t(1));

        window->bringToFront();
        QVERIFY(window->isVisible());
        QVERIFY(!window->isInTray());
        QVERIFY(detached->isVisible());
        QCOMPARE(window->openTabs(), QStringList{reviewId});
    }

    // Opening a tab group of a detached window, as the extension's Open in
    // App does, brings the app back from the tray.
    void openingDetachedTabGroupLeavesTray()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        window->setTrayPresent(true);
        window->hideToTray();
        QVERIFY(window->isInTray());
        QVERIFY(!detached->isVisible());

        window->openTabGroup(releaseNotesId);
        QVERIFY(!window->isInTray());
        QVERIFY(window->isVisible());
        QVERIFY(detached->isVisible());
    }

    // Without a tray there is nowhere to hide, so the window is minimised.
    void hideWithoutTrayMinimises()
    {
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        window->hideToTray();
        QVERIFY(window->isMinimized());
        QVERIFY(!window->isInTray());
    }

    void detachAndMoveBack()
    {
        openSample();
        window->openTabGroup(reviewId, pipelineItemId);
        window->openTabGroup(releaseNotesId);
        QPointer<TabGroupView> view = window->tabGroupView(releaseNotesId);
        QVERIFY(window->detachedWindows().isEmpty());
        QVERIFY(window->tabArea());
        QCOMPARE(window->tabArea()->tabBar(), window->topTabBar());

        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->detachedWindows(), QList<DetachedWindow *>{detached.data()});
        QCOMPARE(detached->tabArea()->openTabs(), QStringList{releaseNotesId});
        // The view moves with its pages.
        QCOMPARE(window->tabGroupView(releaseNotesId), view.data());
        QCOMPARE(view->window(), detached.data());
        QCOMPARE(detached->windowTitle(), QStringLiteral("Release notes - Mirante Pages"));
        QVERIFY(detached->isVisible());
        // The same size, a little right of and below the main window.
        QCOMPARE(detached->size(), window->size());
        QCOMPARE(detached->pos(), window->pos() + QPoint(32, 32));
        // Saved at once.
        const OpenTabsState saved = settings->openTabs(sampleDir);
        QCOMPARE(saved.main.tabs, QStringList{reviewId});
        QCOMPARE(saved.detached.size(), std::size_t(1));
        QCOMPARE(saved.detached.front().tabs, QStringList{releaseNotesId});
        QVERIFY(!saved.detached.front().geometry.isEmpty());

        // Opening it from the sidebar shows it where it is.
        window->openTabGroup(releaseNotesId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->tabGroupView(releaseNotesId), view.data());

        // Move to Main Window brings it back, and the empty window closes.
        emit detached->tabArea()->moveToMainRequested(releaseNotesId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), releaseNotesId);
        QCOMPARE(window->tabGroupView(releaseNotesId), view.data());
        QCOMPARE(view->window(), window.get());
        QTRY_VERIFY(detached.isNull());
        QVERIFY(window->detachedWindows().isEmpty());
        QVERIFY(settings->openTabs(sampleDir).detached.empty());
        QCOMPARE(settings->openTabs(sampleDir).main.tabs, (QStringList{reviewId, releaseNotesId}));
    }

    void onlyTabGroupsDetach()
    {
        openSample();
        window->openInbox();
        window->openTrash();
        QCOMPARE(window->detachTab(kInboxId), nullptr);
        QCOMPARE(window->detachTab(kTrashId), nullptr);
        QCOMPARE(window->detachTab(reviewId), nullptr);   // not open
        QVERIFY(window->detachedWindows().isEmpty());
        QCOMPARE(window->openTabs(), (QStringList{kInboxId, kTrashId}));
    }

    void barAndMenuAskToDetach()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        TopTabBar *bar = window->topTabBar();
        emit bar->detachRequested(bar->indexOfTab(reviewId));
        QCOMPARE(window->openTabs(), QStringList{releaseNotesId});
        QCOMPARE(window->detachedWindows().size(), 1);
        DetachedWindow *first = window->detachedWindows().front();
        QCOMPARE(first->tabArea()->openTabs(), QStringList{reviewId});

        // From a detached window to another one.
        first->tabArea()->openTabGroup(mockupsId);
        emit first->tabArea()->detachRequested(mockupsId);
        QCOMPARE(window->detachedWindows().size(), 2);
        QCOMPARE(first->tabArea()->openTabs(), QStringList{reviewId});
        QCOMPARE(window->detachedWindows().at(1)->tabArea()->openTabs(), QStringList{mockupsId});

        // A tab of the main window is closed wherever it is.
        window->closeTab(mockupsId);
        QTRY_COMPARE(window->detachedWindows().size(), 1);
    }

    void closingDetachedWindowClosesItsTabGroups()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QPointer<TabGroupView> view = window->tabGroupView(releaseNotesId);
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        QVERIFY(detached->close());
        QVERIFY(window->detachedWindows().isEmpty());
        QCOMPARE(window->tabGroupView(releaseNotesId), nullptr);
        QTRY_VERIFY(view.isNull());
        QTRY_VERIFY(detached.isNull());
        // Nothing in the workspace changes, and the window is not restored.
        QVERIFY(model->tabGroup(releaseNotesId));
        QVERIFY(settings->openTabs(sampleDir).detached.empty());
        QCOMPARE(window->openTabs(), QStringList{reviewId});
    }

    void openTabsSavedAndRestoredWithWorkspace()
    {
        openSample();
        window->openTabGroup(reviewId, pipelineItemId);
        window->openTabGroup(releaseNotesId);
        window->openInbox();
        window->openTabGroup(mockupsId);
        window->openTabGroup(referencesId);
        DetachedWindow *detached = window->detachTab(mockupsId);
        QVERIFY(detached);
        window->detachTab(referencesId);
        QCOMPARE(window->detachedWindows().size(), 2);
        window->topTabBar()->setCurrentIndex(0);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId, kInboxId}));

        // Another workspace brings back its own, none here, and closes the
        // detached windows.
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QVERIFY(window->openTabs().isEmpty());
        QTRY_VERIFY(window->detachedWindows().isEmpty());
        const OpenTabsState saved = settings->openTabs(sampleDir);
        QCOMPARE(saved.main.tabs, (QStringList{reviewId, releaseNotesId, kInboxId}));
        QCOMPARE(saved.main.current, reviewId);
        QCOMPARE(saved.detached.size(), std::size_t(2));
        QCOMPARE(saved.currentItems.value(reviewId), pipelineItemId);

        openSample();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId, kInboxId}));
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);
        QCOMPARE(window->detachedWindows().size(), 2);
        QCOMPARE(window->detachedWindows().at(0)->tabArea()->openTabs(), QStringList{mockupsId});
        QCOMPARE(window->detachedWindows().at(1)->tabArea()->openTabs(), QStringList{referencesId});
        QVERIFY(qobject_cast<InboxView *>(window->tabArea()->view(kInboxId)));
    }

    void openTabsRestoredAtNextStart()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->detachTab(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        // Closing the main window saves the open tabs before the detached
        // windows close.
        QVERIFY(window->close());
        QTRY_VERIFY(window->detachedWindows().isEmpty());
        QCOMPARE(settings->openTabs(sampleDir).detached.size(), std::size_t(1));

        remakeWindow({});
        window->openStartWorkspace(sampleDir);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->detachedWindows().size(), 1);
        DetachedWindow *restored = window->detachedWindows().front();
        QCOMPARE(restored->tabArea()->openTabs(), QStringList{releaseNotesId});
        // As at start, the workspace opens before the main window shows. The
        // detached window shows with it.
        QVERIFY(!restored->isVisible());
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QVERIFY(restored->isVisible());
    }

    // A quit from the Dock or at logout closes the windows in no fixed
    // order. The open tabs are saved first, with the detached windows.
    void quitSavesDetachedWindowsFirst()
    {
        QuitInOrder order;
        qApp->installEventFilter(&order);
        remakeWindow({});
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));

        order.windows = {detached.data(), window.get()};
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        qApp->removeEventFilter(&order);
        QVERIFY(order.seen);
        QVERIFY(!window->isVisible());
        QTRY_VERIFY(detached.isNull());
        const OpenTabsState saved = settings->openTabs(sampleDir);
        QCOMPARE(saved.main.tabs, QStringList{reviewId});
        QCOMPARE(saved.detached.size(), std::size_t(1));
        QCOMPARE(saved.detached.front().tabs, QStringList{releaseNotesId});
    }

    // Changes that could not be saved: No stops the quit, and the windows
    // and the saving of the open tabs go on.
    void quitCancelledKeepsWindows()
    {
        QuitInOrder order;
        qApp->installEventFilter(&order);
        remakeWindow({});
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        store->setWriteDelay(60000);
        // A folder in the group file's place makes its write fail.
        const QString file = sampleDir + QStringLiteral("/groups/") + workGroupId + QStringLiteral(".json");
        QVERIFY(QFile::remove(file));
        QVERIFY(QDir().mkpath(file));
        Group work = *model->group(workGroupId);
        work.name = QStringLiteral("Office");
        model->setGroup(work);
        QStringList questions;
        window->setConfirm([&questions](const QString &question) {
            questions << question;
            return false;
        });

        order.windows = {detached.data(), window.get()};
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        qApp->removeEventFilter(&order);
        QVERIFY(!quit.isAccepted());
        QVERIFY(!order.seen);
        QCOMPARE(questions, QStringList{QStringLiteral("Some changes could not be saved. Quit anyway?")});
        QVERIFY(window->isVisible());
        QVERIFY(detached);
        QCOMPARE(window->detachedWindows().size(), 1);

        QCoreApplication::processEvents();
        window->openTabGroup(mockupsId);
        QCOMPARE(settings->openTabs(sampleDir).main.tabs, (QStringList{reviewId, mockupsId}));
    }

    // A note's last typing reaches its file when the workspace changes or
    // the window closes: the views write it before the store does.
    void pendingEditsSaved_data()
    {
        QTest::addColumn<bool>("close");
        QTest::newRow("other workspace") << false;
        QTest::newRow("close") << true;
    }

    void pendingEditsSaved()
    {
        QFETCH(bool, close);
        const QString releaseNotesItemId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
        window.reset();
        kinds = std::make_unique<KindRegistry>();
        kinds->add(std::make_unique<LightWebKind>());
        kinds->add(std::make_unique<PendingNoteKind>());
        remakeWindow({});
        openSample();
        store->setWriteDelay(60000);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        window->openTabGroup(releaseNotesId, releaseNotesItemId);
        QTRY_COMPARE(PendingNoteView::made.size(), 1);
        const QString file = sampleDir + QStringLiteral("/tasks/") + reviewTaskId + QStringLiteral(".json");
        QVERIFY(!readFile(file).contains(PendingNoteView::pendingText().toUtf8()));

        if (close)
            QVERIFY(window->close());
        else
            QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QVERIFY(readFile(file).contains(PendingNoteView::pendingText().toUtf8()));
    }

    void restoreSkipsWhatCannotOpen()
    {
        const QString unknown = QStringLiteral("d0000000-0000-4000-8000-000000000099");
        OpenTabsState state;
        state.main.tabs = {unknown, reviewId, kTrashId};
        state.main.current = unknown;
        WindowTabs gone;
        gone.tabs = {unknown};
        WindowTabs twice;
        twice.tabs = {reviewId, mockupsId};
        twice.current = mockupsId;
        state.detached = {gone, twice};
        state.currentItems.insert(mockupsId, QStringLiteral("e0000000-0000-4000-8000-000000000099"));
        settings->setOpenTabs(sampleDir, state);

        openSample();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kTrashId}));
        // A window with nothing to open is not made; a tab group opens once.
        QCOMPARE(window->detachedWindows().size(), 1);
        QCOMPARE(window->detachedWindows().front()->tabArea()->openTabs(), QStringList{mockupsId});
        QCOMPARE(window->detachedWindows().front()->tabArea()->currentTab(), mockupsId);
    }

    void restoreLoadsOnlyCurrentTabGroups()
    {
        OpenTabsState state;
        state.main.tabs = {reviewId, releaseNotesId};
        state.main.current = releaseNotesId;
        settings->setOpenTabs(sampleDir, state);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        ShowRecorder recorder;
        qApp->installEventFilter(&recorder);
        openSample();
        qApp->removeEventFilter(&recorder);
        // Only the current tab group was shown, so only it loads at once.
        QCOMPARE(recorder.shown, QStringList{releaseNotesId});
        QVERIFY(window->tabGroupView(releaseNotesId)->isVisible());
        QVERIFY(window->tabArea()->isVisible());
    }

    void manageProfilesEditsWorkspace()
    {
        QTemporaryDir webData;
        QVERIFY(webData.isValid());
        ProfileManager profiles(webData.path());
        remakeWindow(WebServices{&profiles, nullptr, nullptr, nullptr});
        auto *action = window->findChild<QAction *>(QStringLiteral("manageProfilesAction"));
        QVERIFY(action);
        QCOMPARE(action->text(), QStringLiteral("&Manage Profiles…"));
        QVERIFY(!action->isEnabled());
        openSample();
        QVERIFY(action->isEnabled());
        // The workspace's id chooses its profiles' folder.
        QCOMPARE(profiles.workspace(), model->workspace().id);

        const QString workFolder = profiles.storagePath(workProfileId);
        QVERIFY(QDir().mkpath(workFolder));
        answerNext<ProfilesDialog>([](ProfilesDialog &dialog) {
            dialog.setConfirm([](const QString &) { return true; });
            dialog.deleteProfile(workProfileId);
        });
        action->trigger();
        QCOMPARE(model->workspace().profiles.size(), std::size_t(1));
        QCOMPARE(model->workspace().profiles.front().id, QStringLiteral("default"));
        QTRY_VERIFY(!QDir(workFolder).exists());
        window.reset();
    }

    void manageProfilesCancelled()
    {
        openSample();
        const WorkspaceInfo before = model->workspace();
        QTimer::singleShot(0, window.get(), [this] {
            if (auto *dialog = window->findChild<ProfilesDialog *>()) {
                dialog->setAskName([](const QString &, const QString &) { return QStringLiteral("Home"); });
                dialog->addProfile();
                dialog->reject();
            }
        });
        window->findChild<QAction *>(QStringLiteral("manageProfilesAction"))->trigger();
        QCOMPARE(model->workspace(), before);
    }

    // Only the profiles come from the dialog: a change made elsewhere while
    // it was open stays.
    void manageProfilesKeepsOtherChanges()
    {
        openSample();
        answerNext<ProfilesDialog>([this](ProfilesDialog &dialog) {
            WorkspaceInfo info = model->workspace();
            info.name = QStringLiteral("Renamed elsewhere");
            model->setWorkspace(info);
            dialog.setConfirm([](const QString &) { return true; });
            dialog.deleteProfile(workProfileId);
        });
        window->findChild<QAction *>(QStringLiteral("manageProfilesAction"))->trigger();
        QCOMPARE(model->workspace().name, QStringLiteral("Renamed elsewhere"));
        QCOMPARE(model->workspace().profiles.size(), std::size_t(1));
        QCOMPARE(model->workspace().profiles.front().id, QStringLiteral("default"));
    }

    // A tab group whose task, or whose task's project, is in the trash does
    // not open.
    void trashedTabGroupsDoNotOpen()
    {
        openSample();
        const QString holidaysTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000007");
        const QString flightsTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000008");
        QVERIFY(model->tabGroup(holidaysTabGroupId));
        QVERIFY(model->tabGroup(flightsTabGroupId));
        window->openTabGroup(holidaysTabGroupId);
        window->openTabGroup(flightsTabGroupId);
        QVERIFY(window->openTabs().isEmpty());
        QCOMPARE(window->tabArea()->openTabGroup(holidaysTabGroupId), nullptr);
        QVERIFY(window->openTabs().isEmpty());
    }

    void settingsSetsCountsAndPool()
    {
        ViewPool pool;
        settings->setHiddenPageLimit(20);
        remakeWindow(WebServices{nullptr, &pool, nullptr, nullptr});
        QCOMPARE(pool.limit(), 20);
        auto *action = window->findChild<QAction *>(QStringLiteral("settingsAction"));
        QVERIFY(action);
        QCOMPARE(action->menuRole(), QAction::PreferencesRole);
        answerNext<SettingsDialog>([](SettingsDialog &dialog) {
            dialog.setHiddenPageLimit(5);
            dialog.setLoadAtOnce(2);
        });
        action->trigger();
        QCOMPARE(settings->hiddenPageLimit(), 5);
        QCOMPARE(settings->loadAtOnce(), 2);
        QCOMPARE(pool.limit(), 5);
        window.reset();
    }

    // The extension's openInApp opens the tab group and shows the window,
    // restored if it was minimised.
    void openInAppOpensTheTabGroup()
    {
        openSample();
        ExtensionServer server(*model, *settings);
        window->setExtension(&server, nullptr);
        window->showMinimized();
        emit server.openInAppRequested(reviewId);
        QCOMPARE(window->currentTab(), reviewId);
        QVERIFY(window->isVisible());
        QVERIFY(!window->isMinimized());

        // A tab group in a detached window stays there.
        window->openTabGroup(mockupsId);
        DetachedWindow *detached = window->detachTab(mockupsId);
        QVERIFY(detached);
        emit server.openInAppRequested(mockupsId);
        QVERIFY(!window->openTabs().contains(mockupsId));
        QVERIFY(detached->isVisible());

        // An unknown tab group opens nothing.
        const QStringList before = window->openTabs();
        emit server.openInAppRequested(QStringLiteral("d0000000-0000-4000-8000-0000000000ff"));
        QCOMPARE(window->openTabs(), before);

        // Without the server, its signals reach the window no more.
        window->setExtension(nullptr, nullptr);
        emit server.openInAppRequested(releaseNotesId);
        QVERIFY(!window->openTabs().contains(releaseNotesId));
        window.reset();
    }

    // Settings… shows the extension's section with the window's server and
    // registration.
    void settingsShowsTheExtension()
    {
        ExtensionServer server(*model, *settings);
        platform::HostRegistration registration(QStringLiteral("com.rrgmc.mirantepages"),
                                                QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg"),
                                                dir->filePath(QStringLiteral("mirantepages-host")));
        registration.setManifestFolder(dir->filePath(QStringLiteral("hosts")));
        window->setExtension(&server, &registration);
        auto *action = window->findChild<QAction *>(QStringLiteral("settingsAction"));
        QVERIFY(action);
        QString hostState;
        bool section = false;
        answerNext<SettingsDialog>([&](SettingsDialog &dialog) {
            section = dialog.findChild<QGroupBox *>(QStringLiteral("extensionSection")) != nullptr;
            hostState = dialog.hostStateText();
        });
        action->trigger();
        QVERIFY(section);
        QCOMPARE(hostState, QStringLiteral("The helper program mirantepages-host is missing"));
        window.reset();
    }


    void darkPaletteRecolorsDots()
    {
        openSample();
        window->openTabGroup(reviewId);
        const QImage light = window->topTabBar()->tabIcon(0).pixmap(16, 16).toImage();
        QPalette dark = QApplication::palette();
        dark.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
        dark.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
        QApplication::setPalette(dark);
        QTRY_VERIFY(window->topTabBar()->tabIcon(0).pixmap(16, 16).toImage() != light);
    }

private:
    // The main window and a detached window, each shown, with a loaded page.
    // Fails the test if any of it is missing.
    void showWithPages(QPointer<DetachedWindow> &detached, QWebEnginePage *&mainPage, QWebEnginePage *&detachedPage)
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        QVERIFY(QTest::qWaitForWindowExposed(detached.data()));
        mainPage = addLoadedPage(window.get());
        QVERIFY(mainPage);
        detachedPage = addLoadedPage(detached.data());
        QVERIFY(detachedPage);
        QVERIFY(mainPage->isVisible());
        QVERIFY(detachedPage->isVisible());
    }

private slots:
    // The offscreen platform does not minimise, but setWindowState() sends
    // the WindowStateChange event that a real minimise sends.
    void minimisingFreezesTheWindowsPages()
    {
        QPointer<DetachedWindow> detached;
        QWebEnginePage *mainPage = nullptr;
        QWebEnginePage *detachedPage = nullptr;
        showWithPages(detached, mainPage, detachedPage);
        if (QTest::currentTestFailed())
            return;

        window->setWindowState(Qt::WindowMinimized);
        QVERIFY(!mainPage->isVisible());
        QTRY_COMPARE(mainPage->lifecycleState(), LifecycleState::Frozen);
        QVERIFY(detachedPage->isVisible());
        QCOMPARE(detachedPage->lifecycleState(), LifecycleState::Active);
        window->setWindowState(Qt::WindowNoState);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(mainPage->isVisible());

        detached->setWindowState(Qt::WindowMinimized);
        QVERIFY(!detachedPage->isVisible());
        QTRY_COMPARE(detachedPage->lifecycleState(), LifecycleState::Frozen);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
        detached->setWindowState(Qt::WindowNoState);
        QCOMPARE(detachedPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(detachedPage->isVisible());

        // A detached window closed while minimised drops its pages.
        detached->setWindowState(Qt::WindowMinimized);
        QTRY_COMPARE(detachedPage->lifecycleState(), LifecycleState::Frozen);
        QVERIFY(detached->close());
        QTRY_VERIFY(detached.isNull());
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
    }

    // Hide on macOS: the app is hidden, and no window is minimised.
    void hidingTheAppFreezesEveryWindow()
    {
        QPointer<DetachedWindow> detached;
        QWebEnginePage *mainPage = nullptr;
        QWebEnginePage *detachedPage = nullptr;
        showWithPages(detached, mainPage, detachedPage);
        if (QTest::currentTestFailed())
            return;

        emit qApp->applicationStateChanged(Qt::ApplicationHidden);
        QVERIFY(!mainPage->isVisible());
        QVERIFY(!detachedPage->isVisible());
        QTRY_COMPARE(mainPage->lifecycleState(), LifecycleState::Frozen);
        QTRY_COMPARE(detachedPage->lifecycleState(), LifecycleState::Frozen);

        // Showing the app thaws every window that is not minimised.
        detached->setWindowState(Qt::WindowMinimized);
        emit qApp->applicationStateChanged(Qt::ApplicationActive);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(mainPage->isVisible());
        QCOMPARE(detachedPage->lifecycleState(), LifecycleState::Frozen);
        detached->setWindowState(Qt::WindowNoState);
        QCOMPARE(detachedPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(detachedPage->isVisible());
    }

    void goToIsInTheViewMenu()
    {
        auto *goTo = window->findChild<QAction *>(QStringLiteral("goToAction"));
        QVERIFY(goTo);
        QCOMPARE(goTo->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_K));
        QCOMPARE(goTo->shortcutContext(), Qt::ApplicationShortcut);
        QMenu *menu = nullptr;
        for (QAction *action : window->menuBar()->actions()) {
            if (action->menu() && action->menu()->actions().contains(goTo))
                menu = action->menu();
        }
        QVERIFY(menu);
        QCOMPARE(menu->title(), QStringLiteral("&View"));
        QCOMPARE(goTo->text(), QStringLiteral("&Go To…"));
    }

    void goToShowsTheSwitcherOverTheActiveWindow()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(window.get()));
        auto *goTo = window->findChild<QAction *>(QStringLiteral("goToAction"));
        QVERIFY(goTo);
        QVERIFY(!window->findChild<Switcher *>());

        goTo->trigger();
        QPointer<Switcher> switcher = window->findChild<Switcher *>();
        QVERIFY(switcher);
        QCOMPARE(switcher->parentWidget(), window.get());
        QVERIFY(switcher->isVisible());

        // In a detached window, Ctrl+K shows the same switcher there.
        QPointer<DetachedWindow> detached = window->detachTab(releaseNotesId);
        QVERIFY(detached);
        detached->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(detached.data()));
        QTest::keyClick(detached.data(), Qt::Key_K, Qt::ControlModifier);
        QCOMPARE(switcher->parentWidget(), detached.data());
        QVERIFY(switcher->isVisible());
        QCOMPARE(window->findChildren<Switcher *>().size(), 0);

        // It goes back to the main window before the detached window closes.
        QVERIFY(detached->close());
        QTRY_VERIFY(detached.isNull());
        QVERIFY(switcher);
        QCOMPARE(switcher->parentWidget(), window.get());
        QVERIFY(switcher->isHidden());

        // Over the main window when the active window is not one of its own.
        QWidget other;
        other.show();
        other.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        goTo->trigger();
        QCOMPARE(switcher->parentWidget(), window.get());
        QCOMPARE(window->findChildren<Switcher *>().size(), 1);
    }

    void switcherOpensTheChosenTabGroup()
    {
        openSample();
        window->findChild<QAction *>(QStringLiteral("goToAction"))->trigger();
        auto *switcher = window->findChild<Switcher *>();
        QVERIFY(switcher);

        SwitcherEntry item;
        item.kind = SwitcherEntry::Kind::Item;
        item.id = pipelineItemId;
        item.tabGroupId = reviewId;
        emit switcher->activated(item);
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);

        SwitcherEntry tabGroup;
        tabGroup.kind = SwitcherEntry::Kind::TabGroup;
        tabGroup.id = releaseNotesId;
        tabGroup.tabGroupId = releaseNotesId;
        emit switcher->activated(tabGroup);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), releaseNotesId);

        // A tab group open in a detached window shows there.
        QPointer<DetachedWindow> detached = window->detachTab(reviewId);
        QVERIFY(detached);
        window->openTabGroup(releaseNotesId);
        emit switcher->activated(item);
        QCOMPARE(window->openTabs(), QStringList{releaseNotesId});
        QCOMPARE(detached->tabArea()->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);

        // A tab group shown in the main window brings it back, also from
        // minimised.
        window->setWindowState(Qt::WindowMinimized);
        QVERIFY(window->isMinimized());
        emit switcher->activated(tabGroup);
        QCOMPARE(window->currentTab(), releaseNotesId);
        QVERIFY(!window->isMinimized());
    }

    // The New Workspace action, with the folder and the name answered by the
    // test. starts and suggested record the start folder and the name offered.
    QAction *newWorkspaceAnswering(const QString &folder, const QString &name, QStringList *starts = nullptr,
                                   QStringList *suggested = nullptr)
    {
        window->setChooseFolder([folder, starts](const QString &, const QString &start) {
            if (starts)
                *starts << start;
            return folder;
        });
        window->setAskName([name, suggested](const QString &, const QString &text) {
            if (suggested)
                *suggested << text;
            return name;
        });
        return window->findChild<QAction *>(QStringLiteral("newWorkspaceAction"));
    }

    void newWorkspaceIsFirstInTheFileMenu()
    {
        const QList<QAction *> menus = window->menuBar()->actions();
        QVERIFY(!menus.isEmpty());
        QMenu *file = menus.first()->menu();
        QVERIFY(file);
        const QList<QAction *> actions = file->actions();
        QVERIFY(!actions.isEmpty());
        QCOMPARE(actions.first()->objectName(), QStringLiteral("newWorkspaceAction"));
        QCOMPARE(actions.first()->text(), QStringLiteral("&New Workspace…"));
        QCOMPARE(actions.first()->shortcut(), QKeySequence(QKeySequence::New));
    }

    void newWorkspaceMakesAndOpensIt()
    {
        QTemporaryDir parent;
        QVERIFY(parent.isValid());
        const QString folder = QDir(parent.path()).filePath(QStringLiteral("Research"));
        QVERIFY(QDir().mkpath(folder));
        const QString absolute = QDir(folder).absolutePath();
        QStringList starts;
        QStringList suggested;
        QAction *action = newWorkspaceAnswering(folder, QStringLiteral("  My research  "), &starts, &suggested);
        QVERIFY(action);
        action->trigger();

        QCOMPARE(starts, QStringList{QString()});   // nothing was open
        QCOMPARE(suggested, QStringList{QStringLiteral("Research")});
        QVERIFY(store::isWorkspace(folder));
        QCOMPARE(window->workspace(), absolute);
        QCOMPARE(model->workspace().name, QStringLiteral("My research"));
        QCOMPARE(window->windowTitle(), QStringLiteral("My research - Mirante Pages"));
        QCOMPARE(window->warningText(), QString());
        QCOMPARE(settings->recentWorkspaces(), QStringList{absolute});
        QCOMPARE(settings->lastWorkspace(), absolute);

        // One group, "Default", with the first colour, written to the folder.
        const std::vector<const Group *> groups = model->groups();
        QCOMPARE(groups.size(), size_t(1));
        QCOMPARE(groups.front()->name, QStringLiteral("Default"));
        QCOMPARE(groups.front()->order, 0);
        QCOMPARE(groups.front()->colour, groupcolours::palette().first());
        QVERIFY(!QUuid(groups.front()->id).isNull());
        const QString groupFile = folder + QStringLiteral("/groups/") + groups.front()->id + QStringLiteral(".json");
        store->flush();
        QTRY_VERIFY(QFileInfo::exists(groupFile));
    }

    void newWorkspaceStartsAtTheOpenWorkspace()
    {
        openSample();
        QStringList starts;
        newWorkspaceAnswering(QString(), QString(), &starts)->trigger();
        QCOMPARE(starts, QStringList{sampleDir});
        // An empty folder answer cancels.
        QCOMPARE(window->workspace(), sampleDir);
        QCOMPARE(window->warningText(), QString());
    }

    void newWorkspaceCancelledName()
    {
        QTemporaryDir folder;
        newWorkspaceAnswering(folder.path(), QStringLiteral("   "))->trigger();
        QVERIFY(!store::isWorkspace(folder.path()));
        QCOMPARE(window->workspace(), QString());
        QCOMPARE(window->warningText(), QString());
    }

    void newWorkspaceOpensAnExistingOne()
    {
        QStringList suggested;
        newWorkspaceAnswering(sampleDir, QStringLiteral("Unused"), nullptr, &suggested)->trigger();
        QVERIFY(suggested.isEmpty());   // no name asked
        QCOMPARE(window->workspace(), sampleDir);
        QCOMPARE(model->workspace().name, QStringLiteral("Sample workspace"));
        // Its groups are as they were: no "Default" is added.
        for (const Group *group : model->groups())
            QVERIFY(group->name != QStringLiteral("Default"));
    }

    void newWorkspaceWarnsWhenItCannot()
    {
        openSample();
        QTemporaryDir parent;
        const QString missing = QDir(parent.path()).filePath(QStringLiteral("gone"));
        newWorkspaceAnswering(missing, QStringLiteral("Gone"))->trigger();
        QCOMPARE(window->warningText(),
                 QStringLiteral("The folder %1 cannot be made a workspace: the folder does not exist.")
                     .arg(QDir::toNativeSeparators(missing)));
        // The open workspace stays.
        QCOMPARE(window->workspace(), sampleDir);
        QCOMPARE(settings->recentWorkspaces(), QStringList{sampleDir});
        QVERIFY(model->tabGroup(reviewId));
    }
};

MP_WEB_TEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
