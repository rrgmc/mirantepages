// Tests MainWindow with the real Store on the sample workspace and the test
// workspaces: the title, the recent list, the warning bar, the open tab groups
// and the breadcrumb, the Inbox and the Trash, the device settings, and the
// commands it passes to its EntityActions: creating, moving by a sidebar drop,
// filing from the Inbox, removing with Undo, and writing pending changes.
//
// Then M3's: the shown tab group saved and restored with each workspace and
// before a quit closes the window, the views' last edits saved before the
// store writes, tab groups in the trash that do not open,
// Manage Profiles… and Settings…, and Help > Check for Updates… with the
// update bar.
//
// Then M4's extension: openInApp opens a tab group, and Settings… shows the
// extension's section.
//
// Then M5's: minimising a window or hiding the app freezes the pages, and
// showing them thaws them; View > Go To… shows the switcher over the
// window, a chosen tab group or item opens its tab group, and a chosen
// task is selected in the sidebar. The toolbar shows and
// hides the sidebar, opens the switcher and the Inbox, and fills its New
// menu from the shown tab group. File > New Workspace…
// makes a folder a workspace with a "Default" group, opens a folder that is
// already one, and shows on the warning bar why a folder cannot be one.
//
// Then M6's: focus tab groups open hidden with their workspace, open from the
// sidebar, EntityActions and the switcher, and are restored when shown.
#include "../support/LightKinds.h"
#include "../support/WebTestMain.h"

#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/SamePage.h"
#include "core/Store.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginVersion.h"
#include "platform/base/HostRegistration.h"
#include "ui/Breadcrumb.h"
#include "ui/PluginNoticeBar.h"
#include "ui/PluginsDialog.h"
#include "ui/DownloadsWindow.h"
#include "ui/DuplicatesDialog.h"
#include "ui/ColourDot.h"
#include "ui/ConflictBar.h"
#include "ui/DestinationPicker.h"
#include "ui/DragData.h"
#include "ui/EntityActions.h"
#include "ui/FrameColour.h"
#include "ui/GroupDialog.h"
#include "ui/InboxView.h"
#include "ui/MainToolBar.h"
#include "ui/MainWindow.h"
#include "ui/ProfilesDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/Sidebar.h"
#include "ui/SidebarTree.h"
#include "ui/SidebarModel.h"
#include "ui/Switcher.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "ui/FavoritesView.h"
#include "ui/RecentView.h"
#include "ui/TrashView.h"
#include "ui/UndoBar.h"
#include "ui/UpdateBar.h"
#include "ui/UpdateChecks.h"
#include "web/DownloadList.h"
#include "web/PageUnloader.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSet>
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
const QString goTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000003");    // Go 1.25, of a done task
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
const QString vectorItemId = QStringLiteral("e0000000-0000-4000-8000-000000000014");      // the Inbox's web page
const QString focusId = QStringLiteral("90000000-0000-4000-8000-000000000001");           // written by tests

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

    // Adds a focus tab group "Today" to the sample's copy, with the pipeline
    // of Review MR 13500 and the Inbox's web page.
    static bool writeFocusGroup()
    {
        QDir to(sampleDir);
        if (!to.mkpath(QStringLiteral("focus")))
            return false;
        QFile file(to.filePath(QStringLiteral("focus/%1.json").arg(focusId)));
        if (!file.open(QIODevice::WriteOnly))
            return false;
        const QJsonObject json{
            {QStringLiteral("schemaVersion"), 1},
            {QStringLiteral("id"), focusId},
            {QStringLiteral("name"), QStringLiteral("Today")},
            {QStringLiteral("colour"), QStringLiteral("blue")},
            {QStringLiteral("order"), 0},
            {QStringLiteral("items"), QJsonArray{pipelineItemId, vectorItemId}},
        };
        return file.write(QJsonDocument(json).toJson()) > 0;
    }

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
        QVERIFY(window->breadcrumb());
        auto *label = qobject_cast<QLabel *>(currentPage());
        QVERIFY(label);
        QCOMPARE(label->text(), emptyText());
    }

    // No key is on two of the menus' actions or the window's own: Qt then
    // reports an ambiguous shortcut and runs neither.
    void noKeyOnTwoActions()
    {
        openSample();
        QList<QAction *> actions = window->actions();
        QList<QMenu *> menus;
        for (QAction *action : window->menuBar()->actions()) {
            if (action->menu())
                menus << action->menu();
        }
        while (!menus.isEmpty()) {
            QMenu *menu = menus.takeFirst();
            for (QAction *action : menu->actions()) {
                if (action->menu())
                    menus << action->menu();
                else
                    actions << action;
            }
        }
        QHash<QKeySequence, QString> owners;
        QSet<QAction *> seen;
        for (QAction *action : std::as_const(actions)) {
            if (seen.contains(action))
                continue;
            seen.insert(action);
            const QList<QKeySequence> keys = action->shortcuts();
            for (const QKeySequence &key : keys) {
                if (key.isEmpty())
                    continue;
                const QString name = action->text().isEmpty() ? action->objectName() : action->text();
                QVERIFY2(!owners.contains(key), qPrintable(QStringLiteral("%1 is on %2 and %3")
                                                               .arg(key.toString(), owners.value(key), name)));
                owners.insert(key, name);
            }
        }
        QVERIFY(!owners.isEmpty());
    }

    // An instance started with --web-data names its folder in the title and
    // the tray, so it is told apart from the usual one. See decision 0102.
    void ownWebDataFolderInTheTitle()
    {
        const QString folder = dir->filePath(QStringLiteral("trial"));
        const QString shown = QStringLiteral("Mirante Pages (%1)").arg(QDir::toNativeSeparators(folder));
        window->setOwnWebDataFolder(folder);
        QCOMPARE(window->shownAppName(), shown);
        QCOMPARE(window->windowTitle(), shown);
        openSample();
        QCOMPARE(window->windowTitle(), QStringLiteral("Sample workspace - ") + shown);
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
        // The Inbox, Favorites, Recent, the Trash, since the sample has
        // trashed entries, the Focus heading, Work and Personal.
        QCOMPARE(sidebarModel->rowCount(), 7);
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

    // Addresses opened from outside: the picker, then the tab group shows
    // the first new page, and the sidebar selects its row.
    void openedPagesGoThroughThePicker()
    {
        openSample();
        answerDialogs(QString(), reviewId);
        const QStringList before = urlsOf(*model, reviewId);
        window->addOpenedPages({QUrl(QStringLiteral("https://example.org/one")),
                                QUrl(QStringLiteral("https://example.org/two"))});
        const QStringList expected = before
            + QStringList{QStringLiteral("https://example.org/one"), QStringLiteral("https://example.org/two")};
        QCOMPARE(urlsOf(*model, reviewId), expected);
        QCOMPARE(window->currentTab(), reviewId);
        const QString first = model->tabGroup(reviewId)->items.at(std::size_t(before.size())).id;
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), first);
        QCOMPARE(window->sidebar()->currentId(), first);
    }

    // The picker starts at the Inbox, wherever the window is. Chosen, the
    // Inbox shows with the new entries selected. See decision 0065.
    void openedPagesStartAtTheInbox()
    {
        openSample();
        QString offered;
        window->entityActions()->setExec([&offered](QDialog &dialog) {
            auto *picker = qobject_cast<DestinationPicker *>(&dialog);
            if (!picker)
                return false;
            offered = picker->chosenId();
            return true;
        });
        window->openTabGroup(releaseNotesId);
        const std::size_t before = model->inboxEntries().size();
        window->addOpenedPages({QUrl(QStringLiteral("https://example.org/one")),
                                QUrl(QStringLiteral("https://example.org/two"))});
        QCOMPARE(offered, kInboxId);
        QCOMPARE(model->inboxEntries().size(), before + 2);
        QCOMPARE(window->currentTab(), kInboxId);
        auto *inbox = qobject_cast<InboxView *>(currentPage());
        QVERIFY(inbox);
        QStringList urls;
        for (const QString &id : inbox->selectedIds())
            urls << model->inboxEntry(id)->item.config.value(QStringLiteral("url")).toString();
        // Entries of one second list by id, so the order is not checked.
        urls.sort();
        QCOMPARE(urls, (QStringList{QStringLiteral("https://example.org/one"), QStringLiteral("https://example.org/two")}));
    }

    // One tab group shows at a time; the others stay open.
    void openTabGroupShowsIt()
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

        window->openTabGroup(reviewId);
        QCOMPARE(currentPage(), window->tabGroupView(reviewId));
        window->openTabGroup(mockupsId);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId, mockupsId}));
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

    // The sidebar tints the row of what is shown, and follows the current tab.
    void sidebarTintsOpenRow()
    {
        openSample();
        window->sidebar()->reveal(pipelineItemId);
        window->openTabGroup(reviewId, pipelineItemId);
        QCOMPARE(window->sidebar()->openRowId(), pipelineItemId);
        TabGroupView *view = window->tabGroupView(reviewId);
        view->strip()->setCurrentIndex(0);
        QVERIFY(view->currentItemId() != pipelineItemId);
        QCOMPARE(window->sidebar()->openRowId(), view->currentItemId());
        window->openInbox();
        QCOMPARE(window->sidebar()->openRowId(), kInboxId);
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

    void breadcrumbShowsPathNameAndDot()
    {
        openSample();
        window->openTabGroup(reviewId);
        Breadcrumb *breadcrumb = window->breadcrumb();
        QCOMPARE(breadcrumb->texts(), (QStringList{QStringLiteral("Work"), QStringLiteral("Backend"),
                                                   QStringLiteral("Release 2.4"), QStringLiteral("Review MR 13500")}));
        QCOMPARE(breadcrumb->segments().first().id, workGroupId);
        QCOMPARE(breadcrumb->segments().last().id, reviewId);
        QVERIFY(isColourDot(breadcrumb->segments().last().icon));
    }

    void breadcrumbFollowsTabGroup()
    {
        openSample();
        window->openTabGroup(reviewId);
        TabGroup renamed = *model->tabGroup(reviewId);
        renamed.name = QStringLiteral("Review MR 13501");
        renamed.colour = QStringLiteral("red");
        model->setTabGroup(reviewTaskId, renamed);
        QCOMPARE(window->breadcrumb()->texts().last(), QStringLiteral("Review MR 13501"));
        QVERIFY(isColourDot(window->breadcrumb()->segments().last().icon));

        Task task = *model->task(reviewTaskId);
        task.title = QStringLiteral("Release 2.5");
        model->setTask(task);
        QCOMPARE(window->breadcrumb()->texts().at(2), QStringLiteral("Release 2.5"));
    }

    // A click on the breadcrumb's group, project or task selects its row in
    // the sidebar, showing a hidden sidebar first.
    void breadcrumbRevealsInSidebar()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->findChild<QAction *>(QStringLiteral("showSidebar"))->trigger();
        QVERIFY(!window->sidebar()->isVisibleTo(window.get()));
        window->breadcrumb()->button(2)->click();
        QVERIFY(window->sidebar()->isVisibleTo(window.get()));
        QCOMPARE(window->sidebar()->currentId(), reviewTaskId);
        window->breadcrumb()->button(0)->click();
        QCOMPARE(window->sidebar()->currentId(), workGroupId);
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
        // The shown one closed: the empty state shows.
        QCOMPARE(window->currentTab(), QString());
        QCOMPARE(qobject_cast<QLabel *>(currentPage())->text(), emptyText());
        // Nothing in the workspace changes.
        QVERIFY(model->tabGroup(releaseNotesId));

        window->closeTab(reviewId);
        QVERIFY(window->openTabs().isEmpty());
        QCOMPARE(qobject_cast<QLabel *>(currentPage())->text(), emptyText());
        // An id that is not open changes nothing.
        window->closeTab(reviewId);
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
        QCOMPARE(window->breadcrumb()->texts(), QStringList{QStringLiteral("Inbox")});
        const QIcon icon = window->breadcrumb()->segments().first().icon;
        QVERIFY(!icon.isNull());
        QVERIFY(!isColourDot(icon));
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

        // Opening it again only shows it.
        window->openTabGroup(reviewId);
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
        // Saved for this monitor setup.
        QVERIFY(!settings->lastWindowSetup().isEmpty());
        const auto place = settings->windowPlace(settings->lastWindowSetup());
        QVERIFY(place);
        QCOMPARE(place->normalGeometry.size(), QSize(760, 500));
        QVERIFY(!place->maximized);
        QVERIFY(!settings->splitterState().isEmpty());

        MainWindow again(*model, *store, *settings, *kinds);
        QCOMPARE(again.size(), QSize(760, 500));
    }

    // A place saved for other monitors, on one that is not here, comes to
    // the screens there are. See decision 0101.
    void placeFromAnotherSetupKeptOnTheScreens()
    {
        settings->setWindowPlace(QStringLiteral("2560x1080-2560+0,3440x1440+0+0"),
                                 {QRect(-2400, 100, 760, 500), false});
        MainWindow again(*model, *store, *settings, *kinds);
        QCOMPARE(again.size(), QSize(760, 500));
        const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
        QVERIFY(screen.contains(again.geometry()));
    }

    // Version 1.11.1 and earlier saved Qt's saveGeometry() bytes: they are read
    // when no place is saved, and dropped at the next save.
    void oldGeometryRead()
    {
        QWidget source;
        source.setGeometry(QRect(20, 40, 740, 490));
        QSettings(iniFile(), QSettings::IniFormat).setValue(QStringLiteral("window/geometry"), source.saveGeometry());
        QVERIFY(!settings->oldWindowGeometry().isEmpty());

        MainWindow again(*model, *store, *settings, *kinds);
        QCOMPARE(again.size(), QSize(740, 490));
        again.close();
        QVERIFY(settings->windowPlace(settings->lastWindowSetup()));
        QVERIFY(settings->oldWindowGeometry().isEmpty());
    }

    // View > Sidebar (F4), the toolbar's Sidebar button and the sidebar's «
    // button hide the sidebar; the button or the action again shows it.
    // Whether it shows is kept at close, with the width it had.
    void sidebarHidesAndShows()
    {
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto *action = window->findChild<QAction *>(QStringLiteral("showSidebar"));
        QVERIFY(action);
        QCOMPARE(action->shortcut(), QKeySequence(Qt::Key_F4));
        auto *toolBar = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"));
        QVERIFY(toolBar);
        QToolButton *button = toolBar->sidebarButton();
        QVERIFY(action->isChecked());
        QVERIFY(window->sidebar()->isVisible());
        QVERIFY(button->isChecked());
        const int width = window->sidebar()->width();

        action->trigger();
        QVERIFY(!window->sidebar()->isVisible());
        QVERIFY(!button->isChecked());
        button->click();
        QVERIFY(window->sidebar()->isVisible());
        QVERIFY(action->isChecked());
        QVERIFY(button->isChecked());
        button->click();
        QVERIFY(!window->sidebar()->isVisible());
        QVERIFY(!action->isChecked());
        button->click();

        window->sidebar()->findChild<QToolButton *>(QStringLiteral("hideSidebar"))->click();
        QVERIFY(!window->sidebar()->isVisible());
        QVERIFY(!action->isChecked());
        QVERIFY(!button->isChecked());
        window->close();
        QVERIFY(!settings->sidebarShown());

        MainWindow again(*model, *store, *settings, *kinds);
        again.show();
        QVERIFY(QTest::qWaitForWindowExposed(&again));
        QVERIFY(!again.sidebar()->isVisible());
        QVERIFY(!again.findChild<MainToolBar *>(QStringLiteral("mainToolBar"))->sidebarButton()->isChecked());
        again.findChild<QAction *>(QStringLiteral("showSidebar"))->trigger();
        QVERIFY(again.sidebar()->isVisible());
        QCOMPARE(again.sidebar()->width(), width);
        again.close();
        QVERIFY(settings->sidebarShown());
    }

    // F4 reaches the app while a page has the focus, as app shortcuts do
    // (docs/web-views.md#page-behaviour), and the page does not see it.
    void sidebarKeyWhileAPageHasTheFocus()
    {
        window->show();
        window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(window.get()));
        QWebEnginePage *page = addLoadedPage(window.get());
        QVERIFY(page);
        bool done = false;
        page->runJavaScript(QStringLiteral("window.keys = [];"
                                           "document.addEventListener('keydown', e => window.keys.push(e.key)); 0"),
                            [&done](const QVariant &) { done = true; });
        QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
        QWidget *focus = QWebEngineView::forPage(page)->focusProxy();
        QVERIFY(focus);
        focus->setFocus(Qt::OtherFocusReason);
        QTRY_VERIFY(focus->hasFocus());
        QVERIFY(window->sidebar()->isVisible());

        QTest::keyClick(window->windowHandle(), Qt::Key_F4);
        QTRY_VERIFY(!window->sidebar()->isVisible());
        // A key the app does not take reaches the page, so the page listens.
        QTest::keyClick(window->windowHandle(), Qt::Key_X);
        QString keys;
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
                                     done = false;
                                     page->runJavaScript(QStringLiteral("window.keys.join(',')"),
                                                         [&](const QVariant &value) {
                                                             keys = value.toString();
                                                             done = true;
                                                         });
                                     return QTest::qWaitFor([&] { return done; }, 5000) && keys.contains(QLatin1Char('x'));
                                 }()),
                                 10000);
        QVERIFY2(!keys.contains(QLatin1String("F4")), qPrintable(keys));

        QTest::keyClick(window->windowHandle(), Qt::Key_F4);
        QTRY_VERIFY(window->sidebar()->isVisible());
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

    // File > Show Workspace Folder opens the open folder, and is disabled
    // until one opens and for the compiled-in sample, which has none.
    void showWorkspaceFolder()
    {
        QStringList opened;
        window->setFolderOpener([&opened](const QString &folder) { opened.append(folder); });
        auto *action = window->findChild<QAction *>(QStringLiteral("showWorkspaceFolder"));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        window->openSampleWorkspace();
        QVERIFY(!action->isEnabled());
        action->trigger();
        QVERIFY(opened.isEmpty());
        openSample();
        QVERIFY(action->isEnabled());
        action->trigger();
        QCOMPARE(opened, QStringList{sampleDir});
    }

    // File > Find Duplicate Pages… opens one window, which closes when
    // another workspace opens. See docs/ui.md#duplicate-pages.
    void findDuplicatesOpensOneWindow()
    {
        auto *action = window->findChild<QAction *>(QStringLiteral("findDuplicatesAction"));
        QVERIFY(action);
        QCOMPARE(action->text(), QStringLiteral("Find &Duplicate Pages…"));
        QVERIFY(!action->isEnabled());
        openSample();
        QVERIFY(action->isEnabled());
        action->trigger();
        QCOMPARE(window->findChildren<DuplicatesDialog *>().size(), 1);
        DuplicatesDialog *dialog = window->findChild<DuplicatesDialog *>();
        QVERIFY(dialog->isVisible());
        QVERIFY(!dialog->isModal());
        action->trigger();
        QCOMPARE(window->findChildren<DuplicatesDialog *>().size(), 1);
        openSample();
        QTRY_VERIFY(window->findChildren<DuplicatesDialog *>().isEmpty());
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
        QCOMPARE(window->breadcrumb()->texts(), (QStringList{QStringLiteral("Work"), QStringLiteral("Website"),
                                                             QStringLiteral("Redesign"),
                                                             QStringLiteral("Review MR 13500")}));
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
        emit window->sidebar()->removeRequested(SidebarModel::Kind::TabGroup, {releaseNotesId});
        QCOMPARE(model->tabGroup(releaseNotesId), nullptr);
        QTRY_VERIFY(window->openTabs().isEmpty());
        UndoBar *bar = undoBar();
        QVERIFY(!bar->isHidden());
        QCOMPARE(bar->text(), QStringLiteral("Removed 'Release notes'."));
        emit bar->undoRequested();
        QVERIFY(model->tabGroup(releaseNotesId));
        QCOMPARE(model->taskOfTabGroup(releaseNotesId)->id, reviewTaskId);

        // Opening another workspace hides the bar.
        emit window->sidebar()->removeRequested(SidebarModel::Kind::TabGroup, {releaseNotesId});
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
        QCOMPARE(window->breadcrumb()->texts(), QStringList{QStringLiteral("Trash")});
        const QIcon icon = window->breadcrumb()->segments().first().icon;
        QVERIFY(!icon.isNull());
        QVERIFY(!isColourDot(icon));
        QCOMPARE(window->tabGroupView(kTrashId), nullptr);
        auto *trash = qobject_cast<TrashView *>(currentPage());
        QVERIFY(trash);
        // The trashed project with its task, then the trashed task.
        QCOMPARE(trash->shownIds(), (QStringList{oldTripProjectId, flightsTaskId, holidaysTaskId}));

        // Opening it again only shows it.
        window->openTabGroup(reviewId);
        window->openTrash();
        QCOMPARE(window->openTabs(), (QStringList{reviewId, kTrashId}));
        QCOMPARE(window->currentTab(), kTrashId);

        window->closeTab(kTrashId);
        QCOMPARE(window->openTabs(), QStringList{reviewId});
    }

    // Favorites open from the sidebar, like the Trash; a row opens its item
    // in its tab group and selects its row in the sidebar.
    void favoritesTab()
    {
        openSample();
        window->entityActions()->setFavorite({pipelineItemId}, true);
        emit window->sidebar()->favoritesOpenRequested();
        QCOMPARE(window->openTabs(), QStringList{kFavoritesId});
        QCOMPARE(window->currentTab(), kFavoritesId);
        QCOMPARE(window->breadcrumb()->texts(), QStringList{QStringLiteral("Favorites")});
        QCOMPARE(window->tabGroupView(kFavoritesId), nullptr);
        QCOMPARE(window->sidebar()->openRowId(), kFavoritesId);
        auto *favorites = qobject_cast<FavoritesView *>(currentPage());
        QVERIFY(favorites);
        QCOMPARE(favorites->shownIds(), QStringList{pipelineItemId});

        favorites->open(pipelineItemId);
        const QString tabGroupId = model->tabGroupOfItem(pipelineItemId)->id;
        QCOMPARE(window->currentTab(), tabGroupId);
        TabStrip *strip = window->tabGroupView(tabGroupId)->strip();
        QCOMPARE(strip->itemAt(strip->currentIndex()), pipelineItemId);
        QCOMPARE(window->sidebar()->currentId(), pipelineItemId);
        QCOMPARE(window->sidebar()->openRowId(), pipelineItemId);

        // Shown again, the same view comes back; it is restored at the next start.
        window->openFavorites();
        QCOMPARE(window->openTabs(), (QStringList{kFavoritesId, tabGroupId}));
        QCOMPARE(window->currentTab(), kFavoritesId);
        openSample();
        QCOMPARE(window->currentTab(), kFavoritesId);
    }

    // Recent opens from the sidebar at its Changed tab; an item shown in a
    // tab is listed first in Opened, and a row opens its item in its tab
    // group. Restoring what was shown at the next start records nothing.
    void recentTab()
    {
        openSample();
        window->openTabGroup(reviewId);
        const QString shownItem = window->tabGroupView(reviewId)->currentItemId();
        QVERIFY(!shownItem.isEmpty());
        emit window->sidebar()->recentOpenRequested();
        QCOMPARE(window->currentTab(), kRecentId);
        QCOMPARE(window->breadcrumb()->texts(), QStringList{QStringLiteral("Recent")});
        QCOMPARE(window->sidebar()->openRowId(), kRecentId);
        auto *recent = qobject_cast<RecentView *>(currentPage());
        QVERIFY(recent);
        QCOMPARE(recent->currentTab(), RecentView::Tab::Changed);
        QVERIFY(!recent->shownIds(RecentView::Tab::Changed).isEmpty());
        QCOMPARE(recent->shownIds(RecentView::Tab::Opened).value(0), shownItem);

        // A rename moves the item first in Changed.
        Item pipeline = *model->item(pipelineItemId);
        pipeline.title = QStringLiteral("Pipeline renamed");
        model->setItem(model->tabGroupOfItem(pipelineItemId)->id, pipeline);
        QCOMPARE(recent->shownIds(RecentView::Tab::Changed).value(0), pipelineItemId);

        recent->open(pipelineItemId);
        const QString tabGroupId = model->tabGroupOfItem(pipelineItemId)->id;
        QCOMPARE(window->currentTab(), tabGroupId);
        QCOMPARE(window->sidebar()->currentId(), pipelineItemId);
        QCOMPARE(settings->openedItems(window->workspace()).front().itemId, pipelineItemId);

        // Away to Recent and back to the same item: it is recorded again.
        settings->removeOpenedItems(window->workspace(), {pipelineItemId});
        window->openRecent();
        window->openTabGroup(tabGroupId);
        QCOMPARE(settings->openedItems(window->workspace()).front().itemId, pipelineItemId);

        // Restored at the next start, without recording the restored item,
        // even when the tab area reports a change later.
        settings->removeOpenedItems(window->workspace(), {pipelineItemId});
        const QString first = settings->openedItems(window->workspace()).front().itemId;
        openSample();
        QCOMPARE(window->currentTab(), tabGroupId);
        emit window->tabArea()->tabsChanged();
        QCOMPARE(settings->openedItems(window->workspace()).front().itemId, first);
    }

    // Back and Forward move through what was shown, from the History menu
    // and the toolbar, and enable as there is somewhere to go. Opening
    // another workspace starts again from what it shows.
    void backAndForward()
    {
        openSample();
        auto *toolBar = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"));
        auto *back = window->findChild<QAction *>(QStringLiteral("historyBackAction"));
        auto *forward = window->findChild<QAction *>(QStringLiteral("historyForwardAction"));
        QVERIFY(toolBar && back && forward);
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->openInbox();
        QVERIFY(back->isEnabled());
        QVERIFY(toolBar->backButton()->isEnabled());
        QVERIFY(!forward->isEnabled());
        QVERIFY(!toolBar->forwardButton()->isEnabled());

        back->trigger();
        QCOMPARE(window->currentTab(), releaseNotesId);
        toolBar->backButton()->click();
        QCOMPARE(window->currentTab(), reviewId);
        QVERIFY(forward->isEnabled());
        QVERIFY(toolBar->forwardButton()->isEnabled());
        forward->trigger();
        QCOMPARE(window->currentTab(), releaseNotesId);

        // Another tab of the same tab group is a step of its own.
        window->goBack();
        TabGroupView *view = window->tabGroupView(reviewId);
        const QString first = view->currentItemId();
        view->strip()->setCurrentIndex(1);
        QVERIFY(view->currentItemId() != first);
        QVERIFY(!forward->isEnabled());
        window->goBack();
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(view->currentItemId(), first);

        openSample();
        QVERIFY(!back->isEnabled());
        QVERIFY(!forward->isEnabled());
    }

    // Switch to Last Tab goes between the last two things shown, tabs of one
    // tab group too, and starts again with each workspace.
    void switchToLastTab()
    {
        openSample();
        auto *action = window->findChild<QAction *>(QStringLiteral("lastTabAction"));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        QVERIFY(action->isEnabled());
        action->trigger();
        QCOMPARE(window->currentTab(), reviewId);
        action->trigger();
        QCOMPARE(window->currentTab(), releaseNotesId);
        action->trigger();
        QCOMPARE(window->currentTab(), reviewId);

        // Two tabs of one tab group.
        TabGroupView *view = window->tabGroupView(reviewId);
        const QString first = view->currentItemId();
        view->strip()->setCurrentIndex(1);
        const QString second = view->currentItemId();
        QVERIFY(second != first);
        action->trigger();
        QCOMPARE(view->currentItemId(), first);
        action->trigger();
        QCOMPARE(view->currentItemId(), second);

        openSample();
        QVERIFY(!action->isEnabled());
    }

    // History > Changed and Opened list Recent's items; a row opens its
    // item in its tab group, and Show All opens Recent at that tab.
    void historyMenu()
    {
        openSample();
        window->openTabGroup(reviewId, pipelineItemId);
        window->openInbox();
        auto *opened = window->findChild<QMenu *>(QStringLiteral("historyOpenedMenu"));
        auto *changed = window->findChild<QMenu *>(QStringLiteral("historyChangedMenu"));
        QVERIFY(opened && changed);
        emit changed->aboutToShow();
        QVERIFY(changed->actions().size() > 2);
        emit opened->aboutToShow();
        const QList<QAction *> actions = opened->actions();
        actions.constFirst()->trigger();
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);

        actions.constLast()->trigger();   // Show All
        QCOMPARE(window->currentTab(), kRecentId);
        QCOMPARE(qobject_cast<RecentView *>(currentPage())->currentTab(), RecentView::Tab::Opened);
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
        emit window->sidebar()->removeRequested(SidebarModel::Kind::Task, {redesignTaskId});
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

    // With a tray and the choice on, closing hides the app and keeps its
    // views; bringing it to the front shows it again.
    void closeHidesToTray()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        settings->setCloseToTray(true);
        window->setTrayPresent(true);
        QVERIFY(!QApplication::quitOnLastWindowClosed());

        window->close();
        QVERIFY(!window->isVisible());
        QVERIFY(window->isInTray());
        // Saved on hiding, in case the app ends while hidden.
        QVERIFY(settings->windowPlace(settings->lastWindowSetup()));
        QCOMPARE(settings->openTabs(sampleDir).current, releaseNotesId);

        window->bringToFront();
        QVERIFY(window->isVisible());
        QVERIFY(!window->isInTray());
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
    }

    // Back from the tray, the window shows before its unloaded pages load
    // again. Hidden once more before that, they stay unloaded.
    void windowShowsBeforeItsPagesLoad()
    {
        PageUnloader unloader;
        WebServices web;
        web.unloader = &unloader;
        remakeWindow(web);
        QSignalSpy resumes(&unloader, &PageUnloader::resumed);
        window->setTrayPresent(true);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        unloader.setDelay(1);
        window->hideToTray();
        QTRY_VERIFY(unloader.hasUnloaded());

        window->bringToFront();
        QVERIFY(window->isVisible());
        QCOMPARE(resumes.size(), 0);
        window->hideToTray();
        QTest::qWait(150);
        QCOMPARE(resumes.size(), 0);
        QVERIFY(unloader.isHidden());

        window->bringToFront();
        QCOMPARE(resumes.size(), 0);
        QTRY_COMPARE(resumes.size(), 1);
        QVERIFY(!unloader.isHidden());
        window.reset();
    }

    // A monitor switched off while the app is hidden leaves the system, which
    // moves the hidden windows to another monitor and does not move them
    // back. Brought to the front, they return to where they were hidden.
    void returnFromTrayRestoresPlace()
    {
        openSample();
        window->setTrayPresent(true);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        window->setGeometry(QRect(120, 90, 900, 640));
        QWidget other(window.get(), Qt::Window);
        other.setGeometry(QRect(200, 150, 300, 200));
        other.show();
        QVERIFY(QTest::qWaitForWindowExposed(&other));
        const QRect place = window->geometry();
        const QRect otherPlace = other.geometry();

        window->hideToTray();
        QVERIFY(window->isInTray());
        QVERIFY(!other.isVisible());
        // As the system does when the monitor goes.
        window->move(place.topLeft() + QPoint(60, 40));
        other.move(otherPlace.topLeft() + QPoint(60, 40));

        window->bringToFront();
        QVERIFY(window->isVisible());
        QVERIFY(other.isVisible());
        QCOMPARE(window->geometry(), place);
        QCOMPARE(other.geometry(), otherPlace);
    }

    // A quit from the tray saves the place the window was hidden at, not
    // where the system moved it since.
    void quitWhileHiddenSavesThePlaceItWasHiddenAt()
    {
        QuitInOrder order;
        qApp->installEventFilter(&order);
        remakeWindow({});
        window->setTrayPresent(true);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        window->setGeometry(QRect(120, 90, 900, 640));
        QTRY_COMPARE(window->geometry(), QRect(120, 90, 900, 640));
        const QRect place = window->normalGeometry();

        window->hideToTray();
        // As the system does when the monitor goes.
        window->move(place.topLeft() + QPoint(60, 40));
        order.windows = {window.get()};
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        qApp->removeEventFilter(&order);
        QVERIFY(order.seen);
        const auto saved = settings->windowPlace(settings->lastWindowSetup());
        QVERIFY(saved);
        QCOMPARE(saved->normalGeometry, place);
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

    // A Dock click or a start from the Finder brings back a window that is
    // hidden or minimised, maximised if it was, and leaves a shown one alone.
    void reopenBringsTheWindowBack()
    {
        window->setTrayPresent(true);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QVERIFY(!window->reopen());

        window->showMinimized();
        QVERIFY(window->reopen());
        QVERIFY(window->isVisible());
        QVERIFY(!window->isMinimized());

        window->setWindowState(Qt::WindowMaximized);
        window->setWindowState(window->windowState() | Qt::WindowMinimized);
        QVERIFY(window->isMinimized());
        QVERIFY(window->reopen());
        QVERIFY(!window->isMinimized());
        QVERIFY(window->isMaximized());

        window->hideToTray();
        QVERIFY(window->reopen());
        QVERIFY(window->isVisible());
        QVERIFY(!window->isInTray());
    }

    // Each workspace brings back the view it showed last, a tab group at its
    // current item. The other open tab groups are not restored.
    void openTabsSavedAndRestoredWithWorkspace()
    {
        openSample();
        window->openTabGroup(releaseNotesId);
        window->openInbox();
        window->openTabGroup(reviewId, pipelineItemId);
        QCOMPARE(window->openTabs(), (QStringList{releaseNotesId, kInboxId, reviewId}));

        // Another workspace brings back its own, none here.
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QVERIFY(window->openTabs().isEmpty());
        const OpenTabsState saved = settings->openTabs(sampleDir);
        QCOMPARE(saved.current, reviewId);
        QCOMPARE(saved.currentItem, pipelineItemId);

        openSample();
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);

        // The Inbox comes back too.
        window->openInbox();
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        openSample();
        QCOMPARE(window->openTabs(), QStringList{kInboxId});
        QVERIFY(qobject_cast<InboxView *>(window->tabArea()->view(kInboxId)));
    }

    void openTabsRestoredAtNextStart()
    {
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QVERIFY(window->close());
        QCOMPARE(settings->openTabs(sampleDir).current, releaseNotesId);

        remakeWindow({});
        window->openStartWorkspace(sampleDir);
        QCOMPARE(window->openTabs(), QStringList{releaseNotesId});
        QCOMPARE(window->currentTab(), releaseNotesId);
    }

    // A quit from the Dock or at logout closes the windows in no fixed
    // order. What is shown is saved first.
    void quitSavesFirst()
    {
        QuitInOrder order;
        qApp->installEventFilter(&order);
        remakeWindow({});
        openSample();
        window->openTabGroup(reviewId);
        window->openTabGroup(releaseNotesId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));

        order.windows = {window.get()};
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        qApp->removeEventFilter(&order);
        QVERIFY(order.seen);
        QVERIFY(!window->isVisible());
        QCOMPARE(settings->openTabs(sampleDir).current, releaseNotesId);
    }

    // Changes that could not be saved: No stops the quit, and the window and
    // the saving of what is shown go on.
    void quitCancelledKeepsWindow()
    {
        QuitInOrder order;
        qApp->installEventFilter(&order);
        remakeWindow({});
        openSample();
        window->openTabGroup(reviewId);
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

        order.windows = {window.get()};
        QEvent quit(QEvent::Quit);
        QCoreApplication::sendEvent(qApp, &quit);
        qApp->removeEventFilter(&order);
        QVERIFY(!quit.isAccepted());
        QVERIFY(!order.seen);
        QCOMPARE(questions, QStringList{QStringLiteral("Some changes could not be saved. Quit anyway?")});
        QVERIFY(window->isVisible());

        QCoreApplication::processEvents();
        window->openTabGroup(mockupsId);
        QCOMPARE(settings->openTabs(sampleDir).current, mockupsId);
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

    // Removing an open note from the sidebar saves its last typing first,
    // so Undo brings the note back with it.
    void removalSavesPendingEdits()
    {
        const QString releaseNotesItemId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
        window.reset();
        kinds = std::make_unique<KindRegistry>();
        kinds->add(std::make_unique<LightWebKind>());
        kinds->add(std::make_unique<PendingNoteKind>());
        remakeWindow({});
        openSample();
        answerDialogs(QString());
        window->openTabGroup(releaseNotesId, releaseNotesItemId);
        QTRY_COMPARE(PendingNoteView::made.size(), 1);
        const auto text = [this, &releaseNotesItemId] {
            const Item *item = model->item(releaseNotesItemId);
            return item ? item->config.value(QStringLiteral("text")).toString() : QString();
        };
        QVERIFY(text() != PendingNoteView::pendingText());

        emit window->sidebar()->removeRequested(SidebarModel::Kind::Item, {releaseNotesItemId});
        QVERIFY(!model->item(releaseNotesItemId));
        emit undoBar()->undoRequested();
        QCOMPARE(text(), PendingNoteView::pendingText());
    }

    void restoreSkipsWhatCannotOpen()
    {
        settings->setOpenTabs(sampleDir, OpenTabsState{QStringLiteral("d0000000-0000-4000-8000-000000000099"), {}});
        openSample();
        QVERIFY(window->openTabs().isEmpty());

        // An item that is gone leaves the tab group at its first tab. The
        // sample is left first, since leaving it saves what it shows.
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        settings->setOpenTabs(sampleDir,
                              OpenTabsState{reviewId, QStringLiteral("e0000000-0000-4000-8000-000000000099")});
        openSample();
        QCOMPARE(window->openTabs(), QStringList{reviewId});
        QCOMPARE(window->tabGroupView(reviewId)->strip()->currentIndex(), 0);
    }

    void restoreLoadsOnlyCurrentTabGroups()
    {
        settings->setOpenTabs(sampleDir, OpenTabsState{releaseNotesId, {}});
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

    // The window colour reaches the toolbar and the sidebar, at start and on
    // OK in Settings, and nothing else; the toolbar's search field
    // gets a shade of it. None gives the system's colours back.
    void windowColourPaintsTheFrame()
    {
        const QPalette app = QApplication::palette();
        const auto windowOf = [](const QWidget *widget) { return widget->palette().color(QPalette::Window); };
        const QColor plainSidebar = windowOf(window->findChild<Sidebar *>());

        const QColor navy(QStringLiteral("#14213d"));
        settings->setWindowColour(navy.name());
        remakeWindow({});
        auto *bar = window->findChild<MainToolBar *>();
        auto *sidebar = window->findChild<Sidebar *>();
        QCOMPARE(windowOf(bar), navy);
        QCOMPARE(bar->newButton()->palette().color(QPalette::ButtonText), QColor(Qt::white));
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Text), QColor(Qt::white));
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Base), windowOf(sidebar));
        QCOMPARE(bar->searchField()->palette().color(QPalette::Text), QColor(Qt::white));
        QCOMPARE(bar->searchField()->palette().color(QPalette::Base), framecolour::fieldColour(navy));
        QVERIFY(framecolour::fieldColour(navy) != navy);
        QCOMPARE(bar->groupBox()->palette().color(QPalette::ButtonText), QColor(Qt::white));
        auto *hide = sidebar->findChild<QToolButton *>(QStringLiteral("hideSidebar"));
        QCOMPARE(hide->palette().color(QPalette::ButtonText), QColor(Qt::white));
        QCOMPARE(sidebar->tree()->viewport()->palette().color(QPalette::Base), windowOf(sidebar));
        QCOMPARE(windowOf(window->tabArea()), app.color(QPalette::Window));
        QCOMPARE(QApplication::palette().color(QPalette::Window), app.color(QPalette::Window));

        auto *action = window->findChild<QAction *>(QStringLiteral("settingsAction"));
        answerNext<SettingsDialog>([](SettingsDialog &dialog) { dialog.setWindowColour(QStringLiteral("#ffd54a")); });
        action->trigger();
        QCOMPARE(windowOf(bar), QColor(QStringLiteral("#ffd54a")));
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Text), QColor(Qt::black));
        QCOMPARE(hide->palette().color(QPalette::ButtonText), QColor(Qt::black));
        QCOMPARE(sidebar->tree()->viewport()->palette().color(QPalette::Base), windowOf(sidebar));

        // Off the tree, only the sidebar's header has the colour.
        answerNext<SettingsDialog>([&](SettingsDialog &dialog) {
            dialog.setWindowColour(navy.name());
            dialog.setWindowColourOnTree(false);
        });
        action->trigger();
        QCOMPARE(hide->palette().color(QPalette::ButtonText), QColor(Qt::white));
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Base), plainSidebar);
        QCOMPARE(sidebar->tree()->viewport()->palette().color(QPalette::Base), plainSidebar);
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Text), app.color(QPalette::Text));
        answerNext<SettingsDialog>([](SettingsDialog &dialog) { dialog.setWindowColourOnTree(true); });
        action->trigger();
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Text), QColor(Qt::white));
        QCOMPARE(sidebar->tree()->viewport()->palette().color(QPalette::Base), windowOf(sidebar));

        answerNext<SettingsDialog>([](SettingsDialog &dialog) { dialog.setWindowColour(QString()); });
        action->trigger();
        QCOMPARE(windowOf(bar), app.color(QPalette::Window));
        QCOMPARE(bar->searchField()->palette().color(QPalette::Base), app.color(QPalette::Base));
        QCOMPARE(windowOf(sidebar), plainSidebar);
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Base), plainSidebar);
        QCOMPARE(sidebar->tree()->palette().color(QPalette::Text), app.color(QPalette::Text));
    }

    // An open note takes a new Markdown text size on OK.
    void markdownFontSizeReachesViews()
    {
        class View : public ItemView {
        public:
            using ItemView::ItemView;
            int changes = 0;
            void settingsChanged() override { ++changes; }
        };
        auto *view = new View(window->tabArea());
        answerNext<SettingsDialog>([](SettingsDialog &dialog) { dialog.setMarkdownFontSize(18); });
        window->findChild<QAction *>(QStringLiteral("settingsAction"))->trigger();
        QCOMPARE(settings->markdownFontSize(), 18);
        QCOMPARE(view->changes, 1);
        delete view;
    }

    // Help > Check for Updates… is disabled until the window has update
    // checks. A newer version shows on the update bar, and Skip This Version
    // is kept in the device settings.
    void checkForUpdatesShowsTheBar()
    {
        auto *action = window->findChild<QAction *>(QStringLiteral("checkForUpdatesAction"));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        QCOMPARE(action->menuRole(), QAction::ApplicationSpecificRole);

        const QString manifest = dir->filePath(QStringLiteral("update.json"));
        QFile file(manifest);
        QVERIFY(file.open(QIODevice::WriteOnly));
        // Built as an object, since moc does not read raw strings in a class.
        file.write(QJsonDocument(QJsonObject{
                                     {QStringLiteral("schema"), 1},
                                     {QStringLiteral("version"), QStringLiteral("99.0.0")},
                                     {QStringLiteral("tag"), QStringLiteral("v99.0.0")},
                                     {QStringLiteral("notes"), QString()},
                                     {QStringLiteral("url"),
                                      QStringLiteral("https://github.com/rrgmc/mirantepages/releases/tag/v99.0.0")},
                                     {QStringLiteral("assets"), QJsonObject()},
                                 })
                       .toJson());
        file.close();
        UpdateChecks::Options options = UpdateChecks::appOptions();
        options.manifestUrl = QUrl::fromLocalFile(manifest);
        UpdateChecks updates(*settings, options);
        window->setUpdateChecks(&updates);
        QVERIFY(action->isEnabled());

        auto *bar = window->findChild<UpdateBar *>(QStringLiteral("updateBar"));
        QVERIFY(bar);
        QVERIFY(bar->isHidden());
        action->trigger();
        QTRY_VERIFY(!bar->isHidden());
        QCOMPARE(bar->version(), QStringLiteral("99.0.0"));
        bar->findChild<QPushButton *>(QStringLiteral("updateSkip"))->click();
        QCOMPARE(settings->skippedUpdate(), QStringLiteral("99.0.0"));
        QVERIFY(bar->isHidden());
        window.reset();
    }

    // The extension's openInApp opens the tab group, at an item if given, or
    // the Inbox at an entry, and shows the window, restored if it was
    // minimised.
    void openInAppOpensTheTabGroup()
    {
        openSample();
        ExtensionServer server(*model, *settings);
        window->setExtension(&server, nullptr);
        window->showMinimized();
        emit server.openInAppRequested(reviewId, {});
        QCOMPARE(window->currentTab(), reviewId);
        QVERIFY(window->isVisible());
        QVERIFY(!window->isMinimized());

        // From the tray too.
        window->setTrayPresent(true);
        window->hideToTray();
        QVERIFY(window->isInTray());
        emit server.openInAppRequested(mockupsId, {});
        QCOMPARE(window->currentTab(), mockupsId);
        QVERIFY(!window->isInTray());
        QVERIFY(window->isVisible());

        // An unknown tab group opens nothing.
        const QStringList before = window->openTabs();
        emit server.openInAppRequested(QStringLiteral("d0000000-0000-4000-8000-0000000000ff"), {});
        QCOMPARE(window->openTabs(), before);

        // At the item given, with its row selected in the sidebar.
        emit server.openInAppRequested(reviewId, pipelineItemId);
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);
        QCOMPARE(window->sidebar()->currentId(), pipelineItemId);

        // The Inbox, with the entry selected.
        const QString entryId = model->inboxEntries().front()->id;
        emit server.openInboxRequested(entryId);
        QCOMPARE(window->currentTab(), kInboxId);
        QCOMPARE(qobject_cast<InboxView *>(currentPage())->selectedIds(), QStringList{entryId});

        // Pages the extension saved in a tab group: the sidebar selects the
        // first one's row, and nothing opens.
        const QStringList open = window->openTabs();
        emit server.itemsAdded(releaseNotesId, {pipelineItemId, QStringLiteral("other")});
        QCOMPARE(window->sidebar()->currentId(), pipelineItemId);
        QCOMPARE(window->openTabs(), open);
        QCOMPARE(window->currentTab(), kInboxId);

        // Without the server, its signals reach the window no more.
        window->setExtension(nullptr, nullptr);
        emit server.openInAppRequested(releaseNotesId, {});
        QVERIFY(!window->openTabs().contains(releaseNotesId));
        window.reset();
    }

    // Settings… shows the Extension tab with the window's server and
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
            section = dialog.findChild<QWidget *>(QStringLiteral("extensionPage")) != nullptr;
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
        const auto dot = [this] { return window->breadcrumb()->button(3)->icon().pixmap(16, 16).toImage(); };
        const QImage light = dot();
        QPalette dark = QApplication::palette();
        dark.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
        dark.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
        QApplication::setPalette(dark);
        QTRY_VERIFY(dot() != light);
    }

private:
    // The main window, shown, with a loaded page. Fails the test if any of it
    // is missing.
    void showWithPage(QWebEnginePage *&mainPage)
    {
        openSample();
        window->openTabGroup(reviewId);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        mainPage = addLoadedPage(window.get());
        QVERIFY(mainPage);
        QVERIFY(mainPage->isVisible());
    }

private slots:
    // The offscreen platform does not minimise, but setWindowState() sends
    // the WindowStateChange event that a real minimise sends.
    void minimisingFreezesTheWindowsPages()
    {
        QWebEnginePage *mainPage = nullptr;
        showWithPage(mainPage);
        if (QTest::currentTestFailed())
            return;

        window->setWindowState(Qt::WindowMinimized);
        QVERIFY(!mainPage->isVisible());
        QTRY_COMPARE(mainPage->lifecycleState(), LifecycleState::Frozen);
        window->setWindowState(Qt::WindowNoState);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(mainPage->isVisible());
    }

    // Hide on macOS: the app is hidden, and the window is not minimised.
    void hidingTheAppFreezesThePages()
    {
        QWebEnginePage *mainPage = nullptr;
        showWithPage(mainPage);
        if (QTest::currentTestFailed())
            return;

        emit qApp->applicationStateChanged(Qt::ApplicationHidden);
        QVERIFY(!mainPage->isVisible());
        QTRY_COMPARE(mainPage->lifecycleState(), LifecycleState::Frozen);

        // Showing the app thaws them, unless the window is minimised.
        window->setWindowState(Qt::WindowMinimized);
        emit qApp->applicationStateChanged(Qt::ApplicationActive);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Frozen);
        window->setWindowState(Qt::WindowNoState);
        QCOMPARE(mainPage->lifecycleState(), LifecycleState::Active);
        QVERIFY(mainPage->isVisible());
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

    // Ctrl+Shift+1, 2, 4 and 3 open the Inbox, Favorites, Recent and the
    // Trash, from the View menu; the keys of Recent and the Trash are the
    // platform's. See docs/ui.md#toolbar.
    void viewMenuOpensTheInboxFavoritesAndTrash()
    {
        const QList<std::pair<QString, QString>> commands{
            {QStringLiteral("openInboxAction"), kInboxId},
            {QStringLiteral("openFavoritesAction"), kFavoritesId},
            {QStringLiteral("openRecentAction"), kRecentId},
            {QStringLiteral("openTrashAction"), kTrashId},
        };
        const QList<QKeySequence> keys{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_1),
                                       QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_2), platform::openRecentKey(),
                                       platform::openTrashKey()};
        for (qsizetype i = 0; i < commands.size(); ++i) {
            auto *action = window->findChild<QAction *>(commands[i].first);
            QVERIFY2(action, qPrintable(commands[i].first));
            QCOMPARE(action->shortcut(), keys[i]);
            action->trigger();
            QCOMPARE(window->currentTab(), commands[i].second);
        }
        // Again: the open tab is shown, not a second one.
        const QStringList open = window->openTabs();
        window->findChild<QAction *>(QStringLiteral("openInboxAction"))->trigger();
        QCOMPARE(window->currentTab(), kInboxId);
        QCOMPARE(window->openTabs(), open);
    }

    // The toolbar's search field opens the switcher, its Inbox button opens
    // the Inbox and shows its count, and its New menu adds pages to the shown
    // tab group. See docs/ui.md#toolbar.
    void toolbarOpensTheSwitcherAndTheInbox()
    {
        openSample();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto *toolBar = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"));
        QVERIFY(toolBar);

        QVERIFY(!window->findChild<Switcher *>());
        QTest::mouseClick(toolBar->searchField(), Qt::LeftButton);
        auto *switcher = window->findChild<Switcher *>();
        QVERIFY(switcher);
        QVERIFY(switcher->isVisible());
        switcher->hide();

        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox 2"));
        toolBar->inboxButton()->click();
        QCOMPARE(window->currentTab(), kInboxId);
        model->removeInboxEntry(vectorEntryId);
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox 1"));
        model->removeInboxEntry(groceriesEntryId);
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox"));
    }

    // The toolbar's group box chooses the group filter: the sidebar, the
    // Inbox's count and new Inbox entries follow it, a tab group of another
    // group stops showing, and the choice is kept for the workspace. See
    // docs/ui.md#group-filter.
    void toolbarGroupFilterShowsOneGroup()
    {
        const QString personalGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
        openSample();
        auto *toolBar = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"));
        QVERIFY(toolBar);
        QComboBox *box = toolBar->groupBox();
        QCOMPARE(box->count(), 3);
        QCOMPARE(box->itemText(0), QStringLiteral("All Groups"));
        QCOMPARE(box->currentIndex(), 0);
        QVERIFY(window->groupFilter()->isAll());

        window->openTabGroup(reviewId);
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox 2"));

        // A choice in the box, as a click on Personal makes it.
        QSignalSpy chosen(toolBar, &MainToolBar::groupFilterChosen);
        const int personal = box->findData(personalGroupId);
        QVERIFY(personal > 0);
        box->setCurrentIndex(personal);
        emit box->activated(personal);
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(window->groupFilter()->groupId(), personalGroupId);
        QCOMPARE(settings->groupFilter(sampleDir), personalGroupId);

        SidebarModel *sidebarModel = window->sidebar()->model();
        QVERIFY(!sidebarModel->indexOf(workGroupId).isValid());
        QVERIFY(sidebarModel->indexOf(personalGroupId).isValid());
        QVERIFY(!sidebarModel->indexOf(reviewId).isValid());
        // The Work tab group no longer shows; its view stays open.
        QCOMPARE(window->currentTab(), QString());
        QVERIFY(window->openTabs().contains(reviewId));
        // The sample's Inbox entries belong to no group.
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox"));
        QCOMPARE(sidebarModel->data(sidebarModel->indexOf(kInboxId), SidebarModel::CountRole).toInt(), 0);

        // A page added to the Inbox belongs to the chosen group.
        const QString itemId = window->entityActions()->addPageToInbox(QUrl(QStringLiteral("https://example.com/")));
        QVERIFY(!itemId.isEmpty());
        const InboxEntry *added = nullptr;
        for (const InboxEntry *entry : model->inboxEntries()) {
            if (entry->item.id == itemId)
                added = entry;
        }
        QVERIFY(added);
        QCOMPARE(added->group, personalGroupId);
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox 1"));

        // Opening a Work tab group, as from the extension, shows all groups.
        window->openTabGroup(reviewId);
        QVERIFY(window->groupFilter()->isAll());
        QCOMPARE(box->currentIndex(), 0);
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(toolBar->inboxButton()->text(), QStringLiteral("Inbox 3"));
        QVERIFY(settings->groupFilter(sampleDir).isEmpty());

        // The workspace keeps its choice.
        window->chooseGroupFilter(personalGroupId);
        openSample();
        QCOMPARE(window->groupFilter()->groupId(), personalGroupId);
        QCOMPARE(box->currentIndex(), personal);
        QCOMPARE(window->currentTab(), QString());
    }

    // A shown tab group or focus tab group that moves out of the chosen
    // group no longer shows; its view stays open.
    void groupFilterHidesWhatMovesOut()
    {
        const QString personalGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
        QVERIFY(writeFocusGroup());
        openSample();
        window->chooseGroupFilter(workGroupId);

        window->openTabGroup(reviewId);
        QCOMPARE(window->currentTab(), reviewId);
        const Task *task = model->taskOfTabGroup(reviewId);
        QVERIFY(task);
        Project project = *model->project(task->projectId);
        project.groupId = personalGroupId;
        model->setProject(project);
        QCOMPARE(window->currentTab(), QString());
        QVERIFY(window->openTabs().contains(reviewId));

        FocusGroup focus = *model->focusGroup(focusId);
        focus.group = workGroupId;
        model->setFocusGroup(focus);
        emit window->sidebar()->focusGroupOpenRequested(focusId, vectorItemId);
        QCOMPARE(window->currentTab(), focusId);
        focus.group = personalGroupId;
        model->setFocusGroup(focus);
        QCOMPARE(window->currentTab(), QString());
        QVERIFY(window->openTabs().contains(focusId));
    }

    // View > Choose Group… opens the group box's list; View > Show All
    // Groups clears the filter. See docs/ui.md#group-filter.
    void viewMenuChoosesGroups()
    {
        const QString personalGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
        openSample();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        auto *choose = window->findChild<QAction *>(QStringLiteral("chooseGroupAction"));
        auto *all = window->findChild<QAction *>(QStringLiteral("allGroupsAction"));
        QVERIFY(choose);
        QVERIFY(all);
        QCOMPARE(choose->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
        QCOMPARE(all->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_0));

        QComboBox *box = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"))->groupBox();
        choose->trigger();
        QVERIFY(box->view()->isVisible());
        box->hidePopup();

        window->chooseGroupFilter(personalGroupId);
        QCOMPARE(window->groupFilter()->groupId(), personalGroupId);
        all->trigger();
        QVERIFY(window->groupFilter()->isAll());
        QCOMPARE(box->currentIndex(), 0);
        QVERIFY(settings->groupFilter(sampleDir).isEmpty());
    }

    void toolbarNewMenuFollowsTheShownTabGroup()
    {
        openSample();
        auto *toolBar = window->findChild<MainToolBar *>(QStringLiteral("mainToolBar"));
        QVERIFY(toolBar);
        QMenu *menu = toolBar->newButton()->menu();
        QVERIFY(menu);
        const auto action = [menu](const QString &text) -> QAction * {
            for (QAction *candidate : menu->actions()) {
                if (candidate->text() == text)
                    return candidate;
            }
            return nullptr;
        };

        // Nothing shown: no pages, and the sidebar's current row places the rest.
        QVERIFY(window->currentTab().isEmpty());
        window->sidebar()->reveal(workGroupId);
        emit menu->aboutToShow();
        QVERIFY(action(QStringLiteral("New Web Page")));
        QVERIFY(!action(QStringLiteral("New Web Page"))->isEnabled());
        QVERIFY(!action(QStringLiteral("New Markdown Note"))->isEnabled());
        QVERIFY(action(QStringLiteral("New Project…"))->isEnabled());
        QVERIFY(!action(QStringLiteral("New Task…"))->isEnabled());
        QVERIFY(!action(QStringLiteral("New Tab Group…"))->isEnabled());

        window->openTabGroup(releaseNotesId);
        emit menu->aboutToShow();
        QVERIFY(action(QStringLiteral("New Tab Group…"))->isEnabled());
        const qsizetype before = qsizetype(model->tabGroup(releaseNotesId)->items.size());
        action(QStringLiteral("New Markdown Note"))->trigger();
        QCOMPARE(qsizetype(model->tabGroup(releaseNotesId)->items.size()), before + 1);
    }

    void goToShowsTheSwitcherOverTheWindow()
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

        // Ctrl+K hides it and shows it again.
        switcher->hide();
        QTest::keyClick(window.get(), Qt::Key_K, Qt::ControlModifier);
        QVERIFY(switcher->isVisible());
        switcher->hide();

        // Over the main window also when another window is active.
        QWidget other;
        other.show();
        other.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&other));
        goTo->trigger();
        QCOMPARE(switcher->parentWidget(), window.get());
        QCOMPARE(window->findChildren<Switcher *>().size(), 1);
    }

    // The sidebar's tree keys are in the View menu.
    void treeKeysAreInTheViewMenu()
    {
        const std::pair<const char *, QKeyCombination> keys[] = {{"expandAllAction", Qt::Key_F7},
                                                     {"collapseAllAction", Qt::Key_F8},
                                                     {"collapseAllButSelectedAction", Qt::Key_F6},
                                                     {"showSelectedAction", Qt::Key_F5},
                                                     {"expandSelectedAction", Qt::SHIFT | Qt::Key_F7},
                                                     {"collapseSelectedAction", Qt::SHIFT | Qt::Key_F8},
                                                     {"focusSidebarAction", Qt::CTRL | Qt::SHIFT | Qt::Key_E},
                                                     {"showClosedTasks", Qt::CTRL | Qt::SHIFT | Qt::Key_H}};
        for (const auto &[name, key] : keys) {
            auto *action = window->findChild<QAction *>(QString::fromLatin1(name));
            QVERIFY2(action, name);
            QCOMPARE(action->shortcut(), QKeySequence(key));
        }
    }

    // The View menu in groups: what shows, where to go, where the focus
    // goes, the whole tree, then the selected row. See docs/ui.md#the-view-menu.
    void viewMenuIsGrouped()
    {
        auto *goTo = window->findChild<QAction *>(QStringLiteral("goToAction"));
        QVERIFY(goTo);
        QMenu *menu = nullptr;
        for (QAction *action : window->menuBar()->actions()) {
            if (action->menu() && action->menu()->actions().contains(goTo))
                menu = action->menu();
        }
        QVERIFY(menu);
        QStringList names;
        for (QAction *action : menu->actions())
            names << (action->isSeparator() ? QStringLiteral("-") : action->objectName());
        QCOMPARE(names, (QStringList{QStringLiteral("showSidebar"), QStringLiteral("showClosedTasks"),
                                     QStringLiteral("chooseGroupAction"), QStringLiteral("allGroupsAction"),
                                     QStringLiteral("-"), QStringLiteral("goToAction"),
                                     QStringLiteral("openInboxAction"), QStringLiteral("openFavoritesAction"),
                                     QStringLiteral("openRecentAction"), QStringLiteral("openTrashAction"),
                                     QStringLiteral("downloadsAction"), QStringLiteral("-"),
                                     QStringLiteral("showSelectedAction"), QStringLiteral("focusSidebarAction"),
                                     QStringLiteral("focusPageAction"), QStringLiteral("-"),
                                     QStringLiteral("expandAllAction"), QStringLiteral("collapseAllAction"),
                                     QStringLiteral("collapseAllButSelectedAction"), QStringLiteral("-"),
                                     QStringLiteral("expandSelectedAction"),
                                     QStringLiteral("collapseSelectedAction")}));
        QCOMPARE(window->findChild<QAction *>(QStringLiteral("openInboxAction"))->text(),
                 QStringLiteral("Go to &Inbox"));
    }

    // Ctrl+Shift+B moves the focus into the shown tab's view, or into the
    // Inbox's list.
    void focusPageFocusesTheShownView()
    {
        openSample();
        window->show();
        window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(window.get()));
        auto *focusPage = window->findChild<QAction *>(QStringLiteral("focusPageAction"));
        QVERIFY(focusPage);
        QCOMPARE(focusPage->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_B));
        const auto focusIsIn = [](QWidget *widget) {
            QWidget *focus = QApplication::focusWidget();
            return focus && widget && (focus == widget || widget->isAncestorOf(focus));
        };

        window->openTabGroup(reviewId);
        window->findChild<QAction *>(QStringLiteral("focusSidebarAction"))->trigger();
        QTRY_VERIFY(focusIsIn(window->sidebar()));
        focusPage->trigger();
        QTRY_VERIFY(focusIsIn(window->tabGroupView(reviewId)->currentView()));

        window->openInbox();
        window->findChild<QAction *>(QStringLiteral("focusSidebarAction"))->trigger();
        QTRY_VERIFY(focusIsIn(window->sidebar()));
        focusPage->trigger();
        auto *inbox = window->findChild<InboxView *>();
        QVERIFY(inbox);
        QTRY_VERIFY(focusIsIn(inbox));
        QVERIFY(qobject_cast<QAbstractItemView *>(QApplication::focusWidget()));
    }

    // F5 shows a hidden sidebar and reveals the row of the page shown, not
    // the sidebar's selected row elsewhere.
    void showSelectedRevealsTheShownPage()
    {
        openSample();
        auto *sidebar = window->findChild<Sidebar *>();
        QVERIFY(sidebar);
        window->openTabGroup(reviewId, pipelineItemId);
        sidebar->reveal(releaseNotesId);
        sidebar->collapseAll();
        sidebar->collapseAll();
        window->findChild<QAction *>(QStringLiteral("showSidebar"))->trigger();
        QVERIFY(!sidebar->isVisibleTo(window.get()));

        window->findChild<QAction *>(QStringLiteral("showSelectedAction"))->trigger();
        QVERIFY(sidebar->isVisibleTo(window.get()));
        QCOMPARE(sidebar->currentId(), pipelineItemId);
        QVERIFY(sidebar->tree()->isExpanded(sidebar->model()->indexOf(reviewId)));
    }

    // F5 on a temporary tab whose page is saved elsewhere reveals that
    // item; a page saved nowhere reveals the tab group.
    void showSelectedRevealsTheSavedTemporaryPage()
    {
        openSample();
        auto *sidebar = window->findChild<Sidebar *>();
        QVERIFY(sidebar);
        QAction *showSelected = window->findChild<QAction *>(QStringLiteral("showSelectedAction"));
        window->openTabGroup(releaseNotesId);
        TabGroupView *view = window->tabGroupView(releaseNotesId);
        const QString saved = model->item(pipelineItemId)->config.value(QStringLiteral("url")).toString();
        QVERIFY(!saved.isEmpty());

        // The same page with a trailing slash added.
        view->openTemporaryTab(QUrl(saved.endsWith(QLatin1Char('/')) ? saved : saved + QLatin1Char('/')));
        QVERIFY(view->currentItemId().isEmpty());
        sidebar->collapseAll();
        sidebar->collapseAll();
        if (QWidget *focused = QApplication::focusWidget())
            focused->clearFocus();
        showSelected->trigger();
        QCOMPARE(sidebar->currentId(), pipelineItemId);

        view->openTemporaryTab(QUrl(QStringLiteral("https://nowhere.example/page")));
        showSelected->trigger();
        QCOMPARE(sidebar->currentId(), releaseNotesId);
    }

    // F5 outside the sidebar, on the Inbox, Favorites, the Trash or a focus
    // tab group, reveals what it shows, not the sidebar's earlier row.
    // In the sidebar, it reveals the sidebar's selected row. An item of a
    // focus tab group reveals its home row, unless it is an Inbox entry.
    void showSelectedRevealsWhatTheViewShows()
    {
        QVERIFY(writeFocusGroup());
        openSample();
        auto *sidebar = window->findChild<Sidebar *>();
        QVERIFY(sidebar);
        QAction *showSelected = window->findChild<QAction *>(QStringLiteral("showSelectedAction"));
        const auto pressF5 = [&] {
            sidebar->reveal(reviewId);
            if (QWidget *focused = QApplication::focusWidget())
                focused->clearFocus();
            showSelected->trigger();
        };

        window->openInbox();
        pressF5();
        QCOMPARE(sidebar->currentId(), kInboxId);

        window->openTrash();
        pressF5();
        // The Trash's row shows only while the Trash holds something.
        QCOMPARE(window->currentTab(), kTrashId);
        QCOMPARE(sidebar->currentId(), sidebar->model()->indexOf(kTrashId).isValid() ? kTrashId : reviewId);

        window->entityActions()->setFavorite({pipelineItemId}, true);
        window->openFavorites();
        pressF5();
        QCOMPARE(sidebar->currentId(), kFavoritesId);
        auto *favorites = qobject_cast<FavoritesView *>(currentPage());
        QVERIFY(favorites);
        favorites->select({pipelineItemId});
        pressF5();
        QCOMPARE(sidebar->currentId(), pipelineItemId);

        emit window->sidebar()->focusGroupOpenRequested(focusId, vectorItemId);
        pressF5();
        QCOMPARE(sidebar->currentKind(), SidebarModel::Kind::FocusItem);
        QCOMPARE(sidebar->currentId(), vectorItemId);
        QVERIFY(sidebar->tree()->isExpanded(sidebar->model()->indexOf(focusId)));

        // An item with a home row reveals that row, as Show in Sidebar does.
        sidebar->collapseAll();
        sidebar->collapseAll();
        emit window->sidebar()->focusGroupOpenRequested(focusId, pipelineItemId);
        pressF5();
        QCOMPARE(sidebar->currentKind(), SidebarModel::Kind::Item);
        QCOMPARE(sidebar->currentId(), pipelineItemId);
        QVERIFY(sidebar->tree()->isExpanded(sidebar->model()->indexOf(reviewId)));

        // So does its row under the focus tab group, selected in the sidebar.
        sidebar->tree()->setCurrentIndex(sidebar->model()->indexOfFocusItem(focusId, pipelineItemId));
        QCOMPARE(sidebar->currentKind(), SidebarModel::Kind::FocusItem);
        sidebar->tree()->setFocus();
        if (QApplication::focusWidget() == sidebar->tree()) {
            showSelected->trigger();
            QCOMPARE(sidebar->currentKind(), SidebarModel::Kind::Item);
            QCOMPARE(sidebar->currentId(), pipelineItemId);
        }

        // In the sidebar, F5 keeps revealing the sidebar's own row.
        sidebar->reveal(reviewId);
        sidebar->tree()->setFocus();
        if (QApplication::focusWidget() == sidebar->tree()) {
            showSelected->trigger();
            QCOMPARE(sidebar->currentId(), reviewId);
        }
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
        auto *sidebar = window->findChild<Sidebar *>();
        QVERIFY(sidebar);
        sidebar->collapseAll();
        sidebar->collapseAll();
        emit switcher->activated(item);
        QCOMPARE(window->currentTab(), reviewId);
        QCOMPARE(window->tabGroupView(reviewId)->currentItemId(), pipelineItemId);
        // The chosen row shows in the sidebar, selected.
        QCOMPARE(sidebar->currentId(), pipelineItemId);
        QVERIFY(sidebar->tree()->isExpanded(sidebar->model()->indexOf(reviewId)));

        SwitcherEntry tabGroup;
        tabGroup.kind = SwitcherEntry::Kind::TabGroup;
        tabGroup.id = releaseNotesId;
        tabGroup.tabGroupId = releaseNotesId;
        emit switcher->activated(tabGroup);
        QCOMPARE(window->openTabs(), (QStringList{reviewId, releaseNotesId}));
        QCOMPARE(window->currentTab(), releaseNotesId);

        // The chosen tab group brings the window back, also from minimised.
        window->setWindowState(Qt::WindowMinimized);
        QVERIFY(window->isMinimized());
        emit switcher->activated(tabGroup);
        QCOMPARE(window->currentTab(), releaseNotesId);
        QVERIFY(!window->isMinimized());
    }

    // A task chosen in the switcher shows a hidden sidebar, selects the task
    // with its parents expanded, and opens nothing. A done task, or a tab
    // group of one, turns on Show Done and Archived Tasks.
    void switcherFocusesTheChosenTask()
    {
        openSample();
        window->findChild<QAction *>(QStringLiteral("goToAction"))->trigger();
        auto *switcher = window->findChild<Switcher *>();
        QVERIFY(switcher);
        auto *sidebar = window->findChild<Sidebar *>();
        QVERIFY(sidebar);
        sidebar->collapseAll();
        sidebar->collapseAll();
        window->findChild<QAction *>(QStringLiteral("showSidebar"))->trigger();
        QVERIFY(!sidebar->isVisibleTo(window.get()));
        const QStringList openBefore = window->openTabs();
        const QString currentBefore = window->currentTab();

        SwitcherEntry taskEntry;
        taskEntry.kind = SwitcherEntry::Kind::Task;
        taskEntry.id = redesignTaskId;
        emit switcher->activated(taskEntry);
        QVERIFY(sidebar->isVisibleTo(window.get()));
        QVERIFY(window->findChild<QAction *>(QStringLiteral("showSidebar"))->isChecked());
        QCOMPARE(sidebar->currentId(), redesignTaskId);
        QVERIFY(sidebar->tree()->isExpanded(sidebar->model()->indexOf(redesignTaskId).parent()));
        QCOMPARE(window->openTabs(), openBefore);
        QCOMPARE(window->currentTab(), currentBefore);

        Task done = *model->task(redesignTaskId);
        done.state = TaskState::Done;
        model->setTask(done);
        sidebar->setShowClosedTasks(false);
        QVERIFY(!sidebar->model()->indexOf(redesignTaskId).isValid());
        emit switcher->activated(taskEntry);
        QVERIFY(sidebar->showClosedTasks());
        QVERIFY(window->findChild<QAction *>(QStringLiteral("showClosedTasks"))->isChecked());
        QCOMPARE(sidebar->currentId(), redesignTaskId);

        // So does a tab group of a done task.
        Task doneReview = *model->task(reviewTaskId);
        doneReview.state = TaskState::Done;
        model->setTask(doneReview);
        sidebar->setShowClosedTasks(false);
        QVERIFY(!sidebar->model()->indexOf(releaseNotesId).isValid());
        SwitcherEntry tabGroup;
        tabGroup.kind = SwitcherEntry::Kind::TabGroup;
        tabGroup.id = releaseNotesId;
        tabGroup.tabGroupId = releaseNotesId;
        emit switcher->activated(tabGroup);
        QVERIFY(sidebar->showClosedTasks());
        QCOMPARE(sidebar->currentId(), releaseNotesId);
    }

    // Focus tab groups (decision 0056).

    // Opening a workspace opens a hidden view for each focus tab group, with
    // its tabs; nothing is shown. Another workspace closes them.
    void focusGroupsOpenHiddenWithTheWorkspace()
    {
        QVERIFY(writeFocusGroup());
        openSample();
        QCOMPARE(window->openTabs(), QStringList{focusId});
        QVERIFY(window->currentTab().isEmpty());
        TabGroupView *view = window->tabArea()->tabGroupView(focusId);
        QVERIFY(view);
        QCOMPARE(view->source(), TabGroupView::Source::Focus);
        QCOMPARE(view->strip()->count(), 2);
        QVERIFY(view->viewOf(pipelineItemId));
        QVERIFY(view->viewOf(vectorItemId));
        QCOMPARE(currentPage()->objectName(), QStringLiteral("emptyLabel"));
        // The sidebar's Reload and Back to Saved find pages in focus.
        QCOMPARE(window->tabArea()->itemView(vectorItemId), view->viewOf(vectorItemId));

        // With the item's home open too, its page is still the focus one.
        window->openTabGroup(reviewId);
        QCOMPARE(window->openTabs(), (QStringList{focusId, reviewId}));
        QCOMPARE(window->tabArea()->itemView(pipelineItemId), view->viewOf(pipelineItemId));

        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        QVERIFY(window->openTabs().isEmpty());
    }

    // The sidebar, EntityActions and the switcher open a focus tab group; the
    // sidebar tints its row, and the breadcrumb's Focus reveals the heading.
    void focusGroupOpensFromTheSidebar()
    {
        QVERIFY(writeFocusGroup());
        openSample();
        emit window->sidebar()->focusGroupOpenRequested(focusId, vectorItemId);
        QCOMPARE(window->currentTab(), focusId);
        TabGroupView *view = window->tabGroupView(focusId);
        QVERIFY(view);
        QCOMPARE(view->currentItemId(), vectorItemId);
        QCOMPARE(currentPage(), view);
        QCOMPARE(window->openTabs(), QStringList{focusId});
        // The focus tab group's row is collapsed, so it takes the tint.
        QCOMPARE(window->sidebar()->openRowId(), focusId);
        QCOMPARE(window->breadcrumb()->texts(), (QStringList{QStringLiteral("Focus"), QStringLiteral("Today")}));
        window->breadcrumb()->button(0)->click();
        QCOMPARE(window->sidebar()->currentId(), kFocusId);

        window->openInbox();
        emit window->entityActions()->openFocusGroupRequested(focusId, pipelineItemId);
        QCOMPARE(window->currentTab(), focusId);
        QCOMPARE(view->currentItemId(), pipelineItemId);

        window->openInbox();
        window->findChild<QAction *>(QStringLiteral("goToAction"))->trigger();
        auto *switcher = window->findChild<Switcher *>();
        QVERIFY(switcher);
        SwitcherEntry entry;
        entry.kind = SwitcherEntry::Kind::FocusGroup;
        entry.id = focusId;
        emit switcher->activated(entry);
        QCOMPARE(window->currentTab(), focusId);
        QCOMPARE(window->openTabs(), (QStringList{focusId, kInboxId}));
    }

    // A shown focus tab group is saved with its current item, and restored.
    void shownFocusGroupRestored()
    {
        QVERIFY(writeFocusGroup());
        openSample();
        window->openFocusGroup(focusId, vectorItemId);
        QVERIFY(window->openWorkspace(dataDir + QStringLiteral("/problems")));
        const OpenTabsState saved = settings->openTabs(sampleDir);
        QCOMPARE(saved.current, focusId);
        QCOMPARE(saved.currentItem, vectorItemId);

        openSample();
        QCOMPARE(window->openTabs(), QStringList{focusId});
        QCOMPARE(window->currentTab(), focusId);
        QCOMPARE(window->tabGroupView(focusId)->currentItemId(), vectorItemId);
        QCOMPARE(window->sidebar()->openRowId(), focusId);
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

    // The notice bar names a plugin the workspace lists and this computer
    // lacks, and goes once the plugin runs here.
    void pluginNoticeFollowsTheLibrary()
    {
        const QString workspaceFile = QDir(sampleDir).filePath(QStringLiteral("workspace.mirantepages"));
        QFile file(workspaceFile);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        json.insert(QStringLiteral("plugins"),
                    QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("minimal")},
                                           {QStringLiteral("name"), QStringLiteral("Minimal")},
                                           {QStringLiteral("version"), QStringLiteral("1.0.0")}}});
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QVERIFY(file.write(QJsonDocument(json).toJson()) > 0);
        file.close();

        PluginLibrary library(dir->filePath(QStringLiteral("plugins.d")), *settings,
                              *PluginVersion::parse(QStringLiteral("1.0.0")));
        library.setEnabled(true);
        window->setPlugins(&library);
        openSample();
        auto *bar = window->findChild<PluginNoticeBar *>(QStringLiteral("pluginNoticeBar"));
        QVERIFY(bar);
        QTRY_VERIFY(!bar->isHidden());
        QVERIFY(bar->text().contains(QStringLiteral("Minimal")));

        // Installed here, by a debugging folder: the bar goes.
        library.setDeveloperMode(true);
        QCOMPARE(library.addDebugFolder(dataDir + QStringLiteral("/plugins/minimal")), QString());
        QVERIFY(bar->isHidden());
        // Gone again: a hidden bar stays hidden until the next opening.
        library.removeDebugFolder(library.debugFolders().constFirst());
        QVERIFY(bar->isHidden());
        // The library goes before the window: drop the window first.
        window.reset();
    }

    // View > Downloads and the toolbar's button open one Downloads window,
    // and only with a list. The button hides until a download of this run.
    void downloadsWindowOpensOnce()
    {
        auto *action = window->findChild<QAction *>(QStringLiteral("downloadsAction"));
        QVERIFY(action);
        QVERIFY(!action->isEnabled());
        window->showDownloads();
        QVERIFY(!window->findChild<DownloadsWindow *>());

        DownloadList list;
        WebServices web;
        web.downloads = &list;
        remakeWindow(web);
        action = window->findChild<QAction *>(QStringLiteral("downloadsAction"));
        QVERIFY(action->isEnabled());
        auto *button = window->findChild<QToolButton *>(QStringLiteral("toolbarDownloads"));
        QVERIFY(button);
        QVERIFY(button->isHidden());
        action->trigger();
        auto *downloads = window->findChild<DownloadsWindow *>();
        QVERIFY(downloads);
        QVERIFY(downloads->isVisible());
        QVERIFY(downloads->isWindow());
        emit button->clicked();
        QCOMPARE(window->findChildren<DownloadsWindow *>().size(), qsizetype(1));
        // The list goes before the window: drop the window first.
        window.reset();
    }

    // File > Plugins…: hidden without plugins, enabled while they are on,
    // and it opens the Plugins dialog.
    void pluginsMenuEntry()
    {
        auto *action = window->findChild<QAction *>(QStringLiteral("pluginsAction"));
        QVERIFY(action);
        QVERIFY(!action->isVisible());

        PluginLibrary library(dir->filePath(QStringLiteral("plugins.d")), *settings,
                              *PluginVersion::parse(QStringLiteral("1.0.0")));
        window->setPlugins(&library);
        QVERIFY(action->isVisible());
        QVERIFY(!action->isEnabled());

        library.setEnabled(true);
        QVERIFY(action->isEnabled());
        action->trigger();
        auto *dialog = window->findChild<PluginsDialog *>();
        QVERIFY(dialog);
        QVERIFY(dialog->isVisible());
        // One dialog: a second trigger raises it.
        action->trigger();
        QCOMPARE(window->findChildren<PluginsDialog *>().size(), qsizetype(1));

        library.setEnabled(false);
        QVERIFY(!action->isEnabled());
        // The library goes before the window: drop the window first.
        window.reset();
    }
};

MP_WEB_TEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
