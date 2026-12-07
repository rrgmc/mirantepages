// Tests MainWindow with the real Store on the sample workspace and the test
// workspaces: the title, the recent list, the warning bar, the open tab groups
// and their top tabs, the Inbox tab, and the device settings.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/InboxView.h"
#include "ui/MainWindow.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "ui/TopTabBar.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QPointer>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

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

QString emptyText() { return QStringLiteral("Open a tab group from the sidebar."); }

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
        registerKinds(*kinds);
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
        // The Inbox, Work and Personal.
        QCOMPARE(sidebarModel->rowCount(), 3);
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
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace - Mirante Pages"));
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
        const QString expected = QStringLiteral("%1 files could not be read. The first is %2: %3")
                                     .arg(QString::number(problems.size()), problems.front().file,
                                          problems.front().message);
        QCOMPARE(window->warningText(), expected);

        // A workspace without problems hides the bar.
        openSample();
        QCOMPARE(window->warningText(), QString());
    }

    void openingWorkspaceClosesTabs()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openInbox();
        QPointer<TabGroupView> view = window->tabGroupView(reviewId);
        QVERIFY(view);
        openSample();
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
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QTRY_VERIFY(view.isNull());

        model->removeTask(reviewTaskId);
        QVERIFY(window->openTabs().isEmpty());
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
};

QTEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
