// Adapted from mirante-core tests/core/tst_device_settings.cpp.
//
// Tests DeviceSettings on a temporary INI file: the last workspace, the
// recent list, the window's place per monitor setup and the splitter, the sidebar state, recent
// destinations and open tabs of each workspace, the two page counts,
// whether the host's registration is off, the plugin settings, and the
// names of plugin secrets.
#include "core/DeviceSettings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonArray>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QTest>
#include <QUuid>

#include <cstddef>
#include <memory>

using namespace mirantepages;

class TestDeviceSettings : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;

    QString iniPath() const { return dir->filePath(QStringLiteral("settings.ini")); }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
    }

    void cleanup() { dir.reset(); }

    void emptyAtFirst()
    {
        const DeviceSettings device(iniPath());
        QVERIFY(device.lastWorkspace().isEmpty());
        QVERIFY(device.recentWorkspaces().isEmpty());
        QVERIFY(!device.windowPlace(QStringLiteral("800x600+0+0")));
        QVERIFY(device.lastWindowSetup().isEmpty());
        QVERIFY(device.oldWindowGeometry().isEmpty());
        QVERIFY(device.splitterState().isEmpty());
        QVERIFY(device.sidebarShown());
        const SidebarState state = device.sidebarState(QStringLiteral("/work"));
        QVERIFY(state.collapsed.isEmpty());
        QVERIFY(state.expanded.isEmpty());
        QVERIFY(!state.showClosedTasks);
    }

    // Mirante's keys, kept in the file.
    void lastWorkspace()
    {
        {
            DeviceSettings device(iniPath());
            device.setLastWorkspace(QStringLiteral("/work"));
            QCOMPARE(device.lastWorkspace(), QStringLiteral("/work"));
        }
        QCOMPARE(DeviceSettings(iniPath()).lastWorkspace(), QStringLiteral("/work"));
        QCOMPARE(QSettings(iniPath(), QSettings::IniFormat).value(QStringLiteral("workspace/last")).toString(),
                 QStringLiteral("/work"));
    }

    void recentMostRecentFirstWithoutDuplicates()
    {
        DeviceSettings device(iniPath());
        device.addRecentWorkspace(QStringLiteral("/a"));
        device.addRecentWorkspace(QStringLiteral("/b"));
        device.addRecentWorkspace(QStringLiteral("/c"));
        QCOMPARE(device.recentWorkspaces(),
                 (QStringList{QStringLiteral("/c"), QStringLiteral("/b"), QStringLiteral("/a")}));

        // Adding one again moves it first.
        device.addRecentWorkspace(QStringLiteral("/a"));
        QCOMPARE(device.recentWorkspaces(),
                 (QStringList{QStringLiteral("/a"), QStringLiteral("/c"), QStringLiteral("/b")}));

        // An empty path is ignored.
        device.addRecentWorkspace(QString());
        QCOMPARE(device.recentWorkspaces().size(), 3);

        QCOMPARE(DeviceSettings(iniPath()).recentWorkspaces(), device.recentWorkspaces());
        QCOMPARE(QSettings(iniPath(), QSettings::IniFormat).value(QStringLiteral("workspace/recent")).toStringList(),
                 device.recentWorkspaces());
    }

    void recentAtMostTen()
    {
        DeviceSettings device(iniPath());
        for (int i = 0; i < 12; ++i)
            device.addRecentWorkspace(QStringLiteral("/w%1").arg(i));
        const QStringList recent = device.recentWorkspaces();
        QCOMPARE(recent.size(), 10);
        QCOMPARE(recent.first(), QStringLiteral("/w11"));
        QCOMPARE(recent.last(), QStringLiteral("/w2"));
    }

    void removeAndClearRecent()
    {
        DeviceSettings device(iniPath());
        device.addRecentWorkspace(QStringLiteral("/a"));
        device.addRecentWorkspace(QStringLiteral("/b"));
        device.removeRecentWorkspace(QStringLiteral("/a"));
        QCOMPARE(device.recentWorkspaces(), QStringList{QStringLiteral("/b")});
        device.removeRecentWorkspace(QStringLiteral("/unknown"));
        QCOMPARE(device.recentWorkspaces(), QStringList{QStringLiteral("/b")});
        device.clearRecentWorkspaces();
        QVERIFY(device.recentWorkspaces().isEmpty());
        QVERIFY(DeviceSettings(iniPath()).recentWorkspaces().isEmpty());
    }

    void geometryAndSplitter()
    {
        const QByteArray splitter("splitter\x00\x7f", 10);
        {
            DeviceSettings device(iniPath());
            device.setSplitterState(splitter);
            device.setSidebarShown(false);
        }
        const DeviceSettings device(iniPath());
        QCOMPARE(device.splitterState(), splitter);
        QVERIFY(!device.sidebarShown());
    }

    // One place per monitor setup, the setup saved last, and a setup key
    // with the characters setupKey() uses.
    void windowPlacePerSetup()
    {
        const QString both = QStringLiteral("2560x1080-2560+0,3440x1440+0+0");
        const QString one = QStringLiteral("3440x1440+0+0");
        {
            DeviceSettings device(iniPath());
            device.setWindowPlace(both, {QRect(-2400, 60, 1800, 900), false});
            device.setWindowPlace(one, {QRect(100, 80, 2400, 1200), true});
            device.setWindowPlace(QString(), {QRect(1, 2, 3, 4), false});
        }
        const DeviceSettings device(iniPath());
        const auto first = device.windowPlace(both);
        QVERIFY(first);
        QCOMPARE(first->normalGeometry, QRect(-2400, 60, 1800, 900));
        QVERIFY(!first->maximized);
        const auto second = device.windowPlace(one);
        QVERIFY(second);
        QCOMPARE(second->normalGeometry, QRect(100, 80, 2400, 1200));
        QVERIFY(second->maximized);
        QCOMPARE(device.lastWindowSetup(), one);
        QVERIFY(!device.windowPlace(QStringLiteral("1920x1080+0+0")));
        QVERIFY(!device.windowPlace(QString()));
    }

    // Version 1.11.1 and earlier saved Qt's saveGeometry() bytes: they are read
    // until a place is saved.
    void oldWindowGeometryUntilAPlaceIsSaved()
    {
        const QByteArray geometry("\x01\x02\x00\xff geometry", 13);
        QSettings(iniPath(), QSettings::IniFormat).setValue(QStringLiteral("window/geometry"), geometry);
        DeviceSettings device(iniPath());
        QCOMPARE(device.oldWindowGeometry(), geometry);
        device.setWindowPlace(QStringLiteral("800x600+0+0"), {QRect(0, 0, 640, 480), false});
        QVERIFY(device.oldWindowGeometry().isEmpty());
        QVERIFY(DeviceSettings(iniPath()).oldWindowGeometry().isEmpty());
    }

    void sidebarStatePerWorkspace()
    {
        SidebarState work;
        work.collapsed = QStringList{QStringLiteral("g1"), QStringLiteral("p2")};
        work.expanded = QStringList{QStringLiteral("t1")};
        work.showClosedTasks = true;
        SidebarState home;
        home.expanded = QStringList{QStringLiteral("t9"), QStringLiteral("tg9")};

        const QString workDir = dir->filePath(QStringLiteral("work"));
        const QString homeDir = dir->filePath(QStringLiteral("home"));
        {
            DeviceSettings device(iniPath());
            device.setSidebarState(workDir, work);
            device.setSidebarState(homeDir, home);
        }

        const DeviceSettings device(iniPath());
        const SidebarState readWork = device.sidebarState(workDir);
        QCOMPARE(readWork.collapsed, work.collapsed);
        QCOMPARE(readWork.expanded, work.expanded);
        QCOMPARE(readWork.showClosedTasks, true);
        const SidebarState readHome = device.sidebarState(homeDir);
        QVERIFY(readHome.collapsed.isEmpty());
        QCOMPARE(readHome.expanded, home.expanded);
        QCOMPARE(readHome.showClosedTasks, false);

        // The key is the cleaned path, so another spelling of it finds the same state.
        const QString messy = dir->filePath(QStringLiteral("home/../work/."));
        QCOMPARE(device.sidebarState(messy).expanded, work.expanded);
        QVERIFY(device.sidebarState(dir->filePath(QStringLiteral("other"))).expanded.isEmpty());
    }

    // A path can hold characters a settings key cannot, so the key is a hash.
    void sidebarKeyIsAHash()
    {
        const QString workDir = dir->filePath(QStringLiteral("work [1]/a=b"));
        SidebarState state;
        state.collapsed = QStringList{QStringLiteral("g1")};
        {
            DeviceSettings device(iniPath());
            device.setSidebarState(workDir, state);
        }
        QSettings settings(iniPath(), QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("sidebar"));
        const QStringList groups = settings.childGroups();
        QCOMPARE(groups.size(), 1);
        QCOMPARE(groups.first().size(), 40);   // SHA-1 in hex
        QCOMPARE(DeviceSettings(iniPath()).sidebarState(workDir).collapsed, state.collapsed);
    }

    void recentDestinationsMostRecentFirst()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        {
            DeviceSettings device(iniPath());
            QVERIFY(device.recentDestinations(workDir).isEmpty());
            device.addRecentDestination(workDir, QStringLiteral("tg1"));
            device.addRecentDestination(workDir, QStringLiteral("tg2"));
            device.addRecentDestination(workDir, QStringLiteral("tg3"));
            QCOMPARE(device.recentDestinations(workDir),
                     (QStringList{QStringLiteral("tg3"), QStringLiteral("tg2"), QStringLiteral("tg1")}));

            // Adding one again moves it first.
            device.addRecentDestination(workDir, QStringLiteral("tg1"));
            QCOMPARE(device.recentDestinations(workDir),
                     (QStringList{QStringLiteral("tg1"), QStringLiteral("tg3"), QStringLiteral("tg2")}));

            // An empty id or workspace is ignored.
            device.addRecentDestination(workDir, QString());
            device.addRecentDestination(QString(), QStringLiteral("tg9"));
            QCOMPARE(device.recentDestinations(workDir).size(), 3);
            QVERIFY(device.recentDestinations(QString()).isEmpty());
        }
        // Kept in the file.
        QCOMPARE(DeviceSettings(iniPath()).recentDestinations(workDir),
                 (QStringList{QStringLiteral("tg1"), QStringLiteral("tg3"), QStringLiteral("tg2")}));
    }

    // Recent's opened items: most recent first, each once, at most 50, per
    // workspace, kept apart from the open tabs, and removable.
    void openedItems()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        const QString homeDir = dir->filePath(QStringLiteral("home"));
        const QDateTime start(QDate(2026, 12, 11), QTime(10, 0), QTimeZone::UTC);
        {
            DeviceSettings device(iniPath());
            QVERIFY(device.openedItems(workDir).empty());
            device.addOpenedItem(workDir, QStringLiteral("i1"), start);
            device.addOpenedItem(workDir, QStringLiteral("i2"), start.addSecs(60));
            device.addOpenedItem(workDir, QStringLiteral("i1"), start.addSecs(120));
            device.addOpenedItem(homeDir, QStringLiteral("i3"), start);
            device.addOpenedItem(workDir, QString(), start);
            device.addOpenedItem(QString(), QStringLiteral("i4"), start);
            // Saving the open tabs does not clear the list.
            device.setOpenTabs(workDir, OpenTabsState{QStringLiteral("tg1"), QStringLiteral("i1")});
        }
        const DeviceSettings device(iniPath());
        const std::vector<OpenedItem> work = device.openedItems(workDir);
        QCOMPARE(work.size(), std::size_t(2));
        QCOMPARE(work[0].itemId, QStringLiteral("i1"));
        QCOMPARE(work[0].openedAt, start.addSecs(120));
        QCOMPARE(work[1].itemId, QStringLiteral("i2"));
        QCOMPARE(work[1].openedAt, start.addSecs(60));
        QCOMPARE(device.openedItems(homeDir).size(), std::size_t(1));
        QVERIFY(device.openedItems(QString()).empty());

        DeviceSettings changed(iniPath());
        changed.removeOpenedItems(workDir, {QStringLiteral("i1"), QStringLiteral("nope")});
        QCOMPARE(changed.openedItems(workDir).size(), std::size_t(1));
        QCOMPARE(changed.openedItems(workDir)[0].itemId, QStringLiteral("i2"));

        for (int i = 0; i < DeviceSettings::maxOpenedItems + 5; ++i)
            changed.addOpenedItem(workDir, QStringLiteral("n%1").arg(i), start.addSecs(i));
        const std::vector<OpenedItem> full = changed.openedItems(workDir);
        QCOMPARE(int(full.size()), DeviceSettings::maxOpenedItems);
        QCOMPARE(full.front().itemId, QStringLiteral("n%1").arg(DeviceSettings::maxOpenedItems + 4));
    }

    void recentDestinationsAtMostEight()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        DeviceSettings device(iniPath());
        for (int i = 0; i < 11; ++i)
            device.addRecentDestination(workDir, QStringLiteral("tg%1").arg(i));
        const QStringList recent = device.recentDestinations(workDir);
        QCOMPARE(recent.size(), 8);
        QCOMPARE(recent.first(), QStringLiteral("tg10"));
        QCOMPARE(recent.last(), QStringLiteral("tg3"));
    }

    // Each workspace has its own list, keyed by its cleaned path as the
    // sidebar state is.
    void recentDestinationsPerWorkspace()
    {
        const QString workDir = dir->filePath(QStringLiteral("work [1]"));
        const QString homeDir = dir->filePath(QStringLiteral("home"));
        DeviceSettings device(iniPath());
        device.addRecentDestination(workDir, QStringLiteral("a"));
        device.addRecentDestination(homeDir, QStringLiteral("b"));
        device.addRecentDestination(homeDir, QStringLiteral("c"));
        QCOMPARE(device.recentDestinations(workDir), QStringList{QStringLiteral("a")});
        QCOMPARE(device.recentDestinations(homeDir), (QStringList{QStringLiteral("c"), QStringLiteral("b")}));
        QCOMPARE(device.recentDestinations(dir->filePath(QStringLiteral("home/../work [1]/."))),
                 QStringList{QStringLiteral("a")});
        QVERIFY(device.recentDestinations(dir->filePath(QStringLiteral("other"))).isEmpty());

        // The lists do not touch the sidebar state.
        QVERIFY(device.sidebarState(workDir).collapsed.isEmpty());
        QVERIFY(device.sidebarState(workDir).expanded.isEmpty());
    }

    void openTabsEmptyAtFirst()
    {
        const DeviceSettings device(iniPath());
        const OpenTabsState state = device.openTabs(dir->filePath(QStringLiteral("work")));
        QVERIFY(state.current.isEmpty());
        QVERIFY(state.currentItem.isEmpty());
        QVERIFY(device.openTabs(QString()).current.isEmpty());
    }

    void openTabsKeptWithCurrentItem()
    {
        const QString workDir = dir->filePath(QStringLiteral("work [1]"));
        OpenTabsState state;
        state.current = QStringLiteral("odd=id/[x]");
        state.currentItem = QStringLiteral("i1");
        {
            DeviceSettings device(iniPath());
            device.setOpenTabs(workDir, state);
        }

        const DeviceSettings device(iniPath());
        const OpenTabsState read = device.openTabs(workDir);
        QCOMPARE(read.current, state.current);
        QCOMPARE(read.currentItem, state.currentItem);

        // Another spelling of the path finds the same state.
        QCOMPARE(device.openTabs(dir->filePath(QStringLiteral("x/../work [1]/."))).current, state.current);
    }

    void openTabsInboxHasNoItem()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        DeviceSettings device(iniPath());
        OpenTabsState state;
        state.current = QStringLiteral("inbox");
        device.setOpenTabs(workDir, state);
        const OpenTabsState read = device.openTabs(workDir);
        QCOMPARE(read.current, QStringLiteral("inbox"));
        QVERIFY(read.currentItem.isEmpty());
    }

    // A later state leaves nothing of the earlier one.
    void openTabsReplaced()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        DeviceSettings device(iniPath());
        device.setOpenTabs(workDir, OpenTabsState{QStringLiteral("a"), QStringLiteral("i1")});
        device.setOpenTabs(workDir, OpenTabsState{QStringLiteral("b"), QString()});
        const OpenTabsState read = device.openTabs(workDir);
        QCOMPARE(read.current, QStringLiteral("b"));
        QVERIFY(read.currentItem.isEmpty());
        device.setOpenTabs(workDir, OpenTabsState{});
        QVERIFY(device.openTabs(workDir).current.isEmpty());
    }

    // Settings written before decision 0038 hold every open tab group of the
    // main window, detached windows and one current item per tab group. Only
    // the main window's current tab group and its item are read.
    void openTabsReadsTheShownOneOfOlderSettings()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        const QString path = QDir::cleanPath(QFileInfo(workDir).absoluteFilePath());
        const QString group = QStringLiteral("tabs/")
                              + QString::fromLatin1(
                                  QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex());
        {
            QSettings settings(iniPath(), QSettings::IniFormat);
            settings.beginGroup(group);
            settings.setValue(QStringLiteral("main/tabs"), QStringList{QStringLiteral("tg1"), QStringLiteral("tg2")});
            settings.setValue(QStringLiteral("main/current"), QStringLiteral("tg2"));
            settings.beginWriteArray(QStringLiteral("detached"), 1);
            settings.setArrayIndex(0);
            settings.setValue(QStringLiteral("tabs"), QStringList{QStringLiteral("tg3")});
            settings.setValue(QStringLiteral("current"), QStringLiteral("tg3"));
            settings.endArray();
            settings.beginWriteArray(QStringLiteral("currentItems"), 3);
            const QStringList tabGroups{QStringLiteral("tg1"), QStringLiteral("tg2"), QStringLiteral("tg3")};
            for (int i = 0; i < 3; ++i) {
                settings.setArrayIndex(i);
                settings.setValue(QStringLiteral("tabGroup"), tabGroups[i]);
                settings.setValue(QStringLiteral("item"), QStringLiteral("i%1").arg(i + 1));
            }
            settings.endArray();
        }
        const OpenTabsState read = DeviceSettings(iniPath()).openTabs(workDir);
        QCOMPARE(read.current, QStringLiteral("tg2"));
        QCOMPARE(read.currentItem, QStringLiteral("i2"));
    }

    void openTabsPerWorkspace()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        const QString homeDir = dir->filePath(QStringLiteral("home"));
        DeviceSettings device(iniPath());
        device.setOpenTabs(workDir, OpenTabsState{QStringLiteral("w1"), QStringLiteral("i1")});
        device.setOpenTabs(homeDir, OpenTabsState{QStringLiteral("h1"), QStringLiteral("i2")});
        QCOMPARE(device.openTabs(workDir).current, QStringLiteral("w1"));
        QCOMPARE(device.openTabs(workDir).currentItem, QStringLiteral("i1"));
        QCOMPARE(device.openTabs(homeDir).current, QStringLiteral("h1"));
        QCOMPARE(device.openTabs(homeDir).currentItem, QStringLiteral("i2"));
        QVERIFY(device.openTabs(dir->filePath(QStringLiteral("other"))).current.isEmpty());

        // An empty workspace is ignored.
        device.setOpenTabs(QString(), OpenTabsState{QStringLiteral("w2"), {}});
        QVERIFY(device.openTabs(QString()).current.isEmpty());
    }

    void pageCountsDefaults()
    {
        const DeviceSettings device(iniPath());
        QCOMPARE(device.loadAtOnce(), 3);
        QCOMPARE(device.hiddenPageLimit(), 12);
    }

    void pageCountsKept()
    {
        {
            DeviceSettings device(iniPath());
            device.setLoadAtOnce(5);
            device.setHiddenPageLimit(0);
            QCOMPARE(device.loadAtOnce(), 5);
            QCOMPARE(device.hiddenPageLimit(), 0);
        }
        const DeviceSettings device(iniPath());
        QCOMPARE(device.loadAtOnce(), 5);
        QCOMPARE(device.hiddenPageLimit(), 0);
    }

    // Pages unload after 5 minutes hidden by default; 0 is never, and the
    // value is kept between 0 and 240.
    void unloadHiddenAfter()
    {
        {
            DeviceSettings device(iniPath());
            QCOMPARE(device.unloadHiddenAfter(), 5);
            device.setUnloadHiddenAfter(0);
            QCOMPARE(device.unloadHiddenAfter(), 0);
        }
        DeviceSettings device(iniPath());
        QCOMPARE(device.unloadHiddenAfter(), 0);
        device.setUnloadHiddenAfter(-1);
        QCOMPARE(device.unloadHiddenAfter(), 0);
        device.setUnloadHiddenAfter(241);
        QCOMPARE(device.unloadHiddenAfter(), 240);
        device.setUnloadHiddenAfter(30);
        QCOMPARE(DeviceSettings(iniPath()).unloadHiddenAfter(), 30);
    }

    // Downloads ask nothing by default; on is kept.
    void askWhereToSave()
    {
        DeviceSettings device(iniPath());
        QVERIFY(!device.askWhereToSave());
        device.setAskWhereToSave(true);
        QVERIFY(device.askWhereToSave());
        DeviceSettings again(iniPath());
        QVERIFY(again.askWhereToSave());
        again.setAskWhereToSave(false);
        QVERIFY(!again.askWhereToSave());
    }

    // The download folder is the system's, empty, by default; another one
    // is kept, and empty again removes it.
    void downloadFolder()
    {
        DeviceSettings device(iniPath());
        QVERIFY(device.downloadFolder().isEmpty());
        device.setDownloadFolder(QStringLiteral("/tmp/elsewhere"));
        QCOMPARE(DeviceSettings(iniPath()).downloadFolder(), QStringLiteral("/tmp/elsewhere"));
        device.setDownloadFolder(QString());
        QVERIFY(DeviceSettings(iniPath()).downloadFolder().isEmpty());
    }

    // Page icons are on by default; off is kept, and on again removes it.
    void pageIcons()
    {
        {
            DeviceSettings device(iniPath());
            QVERIFY(device.pageIcons());
            device.setPageIcons(false);
            QVERIFY(!device.pageIcons());
        }
        DeviceSettings device(iniPath());
        QVERIFY(!device.pageIcons());
        device.setPageIcons(true);
        QVERIFY(device.pageIcons());
    }

    // The Markdown text size is the system's, 0, by default; another one is
    // kept within its limits, and 0 again removes it.
    void markdownFontSize()
    {
        DeviceSettings device(iniPath());
        QCOMPARE(device.markdownFontSize(), 0);
        device.setMarkdownFontSize(16);
        QCOMPARE(DeviceSettings(iniPath()).markdownFontSize(), 16);
        device.setMarkdownFontSize(500);
        QCOMPARE(device.markdownFontSize(), 72);
        device.setMarkdownFontSize(0);
        QCOMPARE(DeviceSettings(iniPath()).markdownFontSize(), 0);
    }

    // The window colour is the system's, empty, by default; "#rrggbb" is
    // kept in lower case, and anything else removes it.
    void windowColour()
    {
        DeviceSettings device(iniPath());
        QVERIFY(device.windowColour().isEmpty());
        device.setWindowColour(QStringLiteral("#F2B83A"));
        QCOMPARE(DeviceSettings(iniPath()).windowColour(), QStringLiteral("#f2b83a"));
        device.setWindowColour(QStringLiteral("yellow"));
        QVERIFY(device.windowColour().isEmpty());
        QVERIFY(device.windowColourOnTree());
        device.setWindowColourOnTree(false);
        QVERIFY(!DeviceSettings(iniPath()).windowColourOnTree());
    }

    void pageCountsLimited()
    {
        DeviceSettings device(iniPath());
        device.setLoadAtOnce(0);
        QCOMPARE(device.loadAtOnce(), 1);
        device.setLoadAtOnce(11);
        QCOMPARE(device.loadAtOnce(), 10);
        device.setHiddenPageLimit(-1);
        QCOMPARE(device.hiddenPageLimit(), 0);
        device.setHiddenPageLimit(101);
        QCOMPARE(device.hiddenPageLimit(), 100);
    }

    // Values written by hand outside the limits, or not numbers, are read
    // within them.
    void pageCountsReadWithinLimits()
    {
        {
            QSettings settings(iniPath(), QSettings::IniFormat);
            settings.setValue(QStringLiteral("pages/loadAtOnce"), 50);
            settings.setValue(QStringLiteral("pages/hiddenPageLimit"), QStringLiteral("many"));
        }
        const DeviceSettings device(iniPath());
        QCOMPARE(device.loadAtOnce(), 10);
        QCOMPARE(device.hiddenPageLimit(), 12);
    }

    // Off after Unregister, kept in the file; Register turns it on again.
    void hostRegistrationOff()
    {
        {
            DeviceSettings device(iniPath());
            QVERIFY(!device.hostRegistrationOff());
            device.setHostRegistrationOff(true);
            QVERIFY(device.hostRegistrationOff());
        }
        QVERIFY(DeviceSettings(iniPath()).hostRegistrationOff());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(file.value(QStringLiteral("extension/hostRegistrationOff")).toBool());
        {
            DeviceSettings device(iniPath());
            device.setHostRegistrationOff(false);
            QVERIFY(!device.hostRegistrationOff());
        }
        QVERIFY(!DeviceSettings(iniPath()).hostRegistrationOff());
    }

    // The default hotkey until one is saved; a cleared hotkey stays empty
    // instead of falling back to the default.
    void globalHotkey()
    {
        {
            DeviceSettings device(iniPath());
            QCOMPARE(device.globalHotkey(QStringLiteral("Alt+Shift+S")), QStringLiteral("Alt+Shift+S"));
            device.setGlobalHotkey(QStringLiteral("Ctrl+Alt+P"));
        }
        QCOMPARE(DeviceSettings(iniPath()).globalHotkey(QStringLiteral("Alt+Shift+S")), QStringLiteral("Ctrl+Alt+P"));
        {
            DeviceSettings device(iniPath());
            device.setGlobalHotkey(QString());
        }
        QCOMPARE(DeviceSettings(iniPath()).globalHotkey(QStringLiteral("Alt+Shift+S")), QString());
    }

    // Closing quits until the user chooses the tray.
    void closeToTray()
    {
        {
            DeviceSettings device(iniPath());
            QVERIFY(!device.closeToTray());
            device.setCloseToTray(true);
        }
        QVERIFY(DeviceSettings(iniPath()).closeToTray());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(file.value(QStringLiteral("window/closeToTray")).toBool());
    }

    // A Dock click hides the app only once the user chooses it.
    void dockClickHides()
    {
        {
            DeviceSettings device(iniPath());
            QVERIFY(!device.dockClickHides());
            device.setDockClickHides(true);
        }
        QVERIFY(DeviceSettings(iniPath()).dockClickHides());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(file.value(QStringLiteral("window/dockClickHides")).toBool());
    }

    void appearance()
    {
        {
            DeviceSettings device(iniPath());
            QCOMPARE(device.appearance(), Qt::ColorScheme::Unknown);
            device.setAppearance(Qt::ColorScheme::Dark);
        }
        QCOMPARE(DeviceSettings(iniPath()).appearance(), Qt::ColorScheme::Dark);
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QCOMPARE(file.value(QStringLiteral("window/appearance")).toString(), QStringLiteral("dark"));
        }
        DeviceSettings(iniPath()).setAppearance(Qt::ColorScheme::Light);
        QCOMPARE(DeviceSettings(iniPath()).appearance(), Qt::ColorScheme::Light);
        // Following the system again removes the key.
        DeviceSettings(iniPath()).setAppearance(Qt::ColorScheme::Unknown);
        QCOMPARE(DeviceSettings(iniPath()).appearance(), Qt::ColorScheme::Unknown);
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(!file.contains(QStringLiteral("window/appearance")));
    }

    // Plugins are off until the user turns them on; turning them off again
    // removes the key.
    void pluginsEnabled()
    {
        QVERIFY(!DeviceSettings(iniPath()).pluginsEnabled());
        {
            DeviceSettings device(iniPath());
            device.setPluginsEnabled(true);
            QVERIFY(device.pluginsEnabled());
        }
        QVERIFY(DeviceSettings(iniPath()).pluginsEnabled());
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QVERIFY(file.value(QStringLiteral("plugins/enabled")).toBool());
        }
        DeviceSettings(iniPath()).setPluginsEnabled(false);
        QVERIFY(!DeviceSettings(iniPath()).pluginsEnabled());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(!file.contains(QStringLiteral("plugins/enabled")));
    }

    // Plugin developer mode is off until the user turns it on; turning it
    // off again removes the key.
    void pluginDeveloperMode()
    {
        QVERIFY(!DeviceSettings(iniPath()).pluginDeveloperMode());
        DeviceSettings(iniPath()).setPluginDeveloperMode(true);
        QVERIFY(DeviceSettings(iniPath()).pluginDeveloperMode());
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QVERIFY(file.value(QStringLiteral("plugins/developerMode")).toBool());
        }
        DeviceSettings(iniPath()).setPluginDeveloperMode(false);
        QVERIFY(!DeviceSettings(iniPath()).pluginDeveloperMode());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(!file.contains(QStringLiteral("plugins/developerMode")));
    }

    // The debugging folders are kept in order, one folder as well as several;
    // an empty list removes the key.
    void debugPluginFolders()
    {
        QVERIFY(DeviceSettings(iniPath()).debugPluginFolders().isEmpty());
        const QStringList one{QStringLiteral("/dev/notes-board")};
        DeviceSettings(iniPath()).setDebugPluginFolders(one);
        QCOMPARE(DeviceSettings(iniPath()).debugPluginFolders(), one);

        const QStringList two{QStringLiteral("/dev/b"), QStringLiteral("/dev/a, with a comma")};
        DeviceSettings(iniPath()).setDebugPluginFolders(two);
        QCOMPARE(DeviceSettings(iniPath()).debugPluginFolders(), two);
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QVERIFY(file.contains(QStringLiteral("plugins/debugFolders")));
        }

        DeviceSettings(iniPath()).setDebugPluginFolders({});
        QVERIFY(DeviceSettings(iniPath()).debugPluginFolders().isEmpty());
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(!file.contains(QStringLiteral("plugins/debugFolders")));
    }

    // The secrets id is a UUID without braces, made on the first call and
    // kept in the file; another settings file gets another.
    void pluginSecretsIdMadeOnce()
    {
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QVERIFY(!file.contains(QStringLiteral("plugins/secretsId")));
        }
        QString id;
        {
            DeviceSettings device(iniPath());
            id = device.pluginSecretsId();
            QVERIFY(!id.isEmpty());
            QVERIFY(!id.contains(QLatin1Char('{')));
            QVERIFY(!QUuid::fromString(id).isNull());
            QCOMPARE(device.pluginSecretsId(), id);
        }
        QCOMPARE(DeviceSettings(iniPath()).pluginSecretsId(), id);
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QCOMPARE(file.value(QStringLiteral("plugins/secretsId")).toString(), id);
        }

        DeviceSettings other(dir->filePath(QStringLiteral("other.ini")));
        QVERIFY(other.pluginSecretsId() != id);
    }

    // Names are kept in order, one name as well as several, per workspace
    // key and plugin, under plugins/secretNames.
    void pluginSecretNamesRoundTrip()
    {
        const QString ws = QStringLiteral("work");
        const QString plugin = QStringLiteral("com.example.later");
        QVERIFY(DeviceSettings(iniPath()).pluginSecretNames(ws, plugin).isEmpty());

        const QStringList one{QStringLiteral("token")};
        DeviceSettings(iniPath()).setPluginSecretNames(ws, plugin, one);
        QCOMPARE(DeviceSettings(iniPath()).pluginSecretNames(ws, plugin), one);

        const QStringList three{QStringLiteral("z"), QStringLiteral("a.b"), QStringLiteral("m-1_2")};
        DeviceSettings(iniPath()).setPluginSecretNames(ws, plugin, three);
        QCOMPARE(DeviceSettings(iniPath()).pluginSecretNames(ws, plugin), three);
        QVERIFY(DeviceSettings(iniPath()).pluginSecretNames(QStringLiteral("other"), plugin).isEmpty());
        QVERIFY(DeviceSettings(iniPath()).pluginSecretNames(ws, QStringLiteral("other")).isEmpty());

        const QSettings file(iniPath(), QSettings::IniFormat);
        QCOMPARE(file.value(QStringLiteral("plugins/secretNames/work/com.example.later")).toStringList(), three);
    }

    void pluginAccountsRoundTrip()
    {
        const QString ws = QStringLiteral("work");
        QVERIFY(DeviceSettings(iniPath()).pluginAccounts(ws).isEmpty());
        const QJsonArray accounts{QJsonObject{{QStringLiteral("name"), QStringLiteral("GitHub, \"wörk\"")}}};
        DeviceSettings(iniPath()).setPluginAccounts(ws, accounts);
        QCOMPARE(DeviceSettings(iniPath()).pluginAccounts(ws), accounts);
        QVERIFY(DeviceSettings(iniPath()).pluginAccounts(QStringLiteral("other")).isEmpty());
        DeviceSettings(iniPath()).setPluginAccounts(ws, {});
        const QSettings file(iniPath(), QSettings::IniFormat);
        QVERIFY(!file.contains(QStringLiteral("plugins/accounts/work")));
    }

    // An empty list removes the key, and the workspace's group once no
    // plugin is left in it.
    void pluginSecretNamesEmptyRemoves()
    {
        const QString ws = QStringLiteral("work");
        const QString a = QStringLiteral("plugin.a");
        const QString b = QStringLiteral("plugin.b");
        {
            DeviceSettings device(iniPath());
            device.setPluginSecretNames(ws, a, {QStringLiteral("x")});
            device.setPluginSecretNames(ws, b, {QStringLiteral("y")});
            device.setPluginSecretNames(QStringLiteral("home"), a, {QStringLiteral("z")});
        }

        DeviceSettings(iniPath()).setPluginSecretNames(ws, a, {});
        {
            const QSettings file(iniPath(), QSettings::IniFormat);
            QVERIFY(!file.contains(QStringLiteral("plugins/secretNames/work/plugin.a")));
            QVERIFY(file.contains(QStringLiteral("plugins/secretNames/work/plugin.b")));
        }

        DeviceSettings(iniPath()).setPluginSecretNames(ws, b, {});
        QSettings file(iniPath(), QSettings::IniFormat);
        file.beginGroup(QStringLiteral("plugins/secretNames"));
        QCOMPARE(file.childGroups(), QStringList{QStringLiteral("home")});
        file.endGroup();

        // Removing the last one leaves no group of names at all.
        DeviceSettings(iniPath()).setPluginSecretNames(QStringLiteral("home"), a, {});
        QSettings after(iniPath(), QSettings::IniFormat);
        after.beginGroup(QStringLiteral("plugins/secretNames"));
        QVERIFY(after.childGroups().isEmpty());
        QVERIFY(after.childKeys().isEmpty());
    }

    // The workspaces of one plugin, and every plugin with names, sorted and
    // once each.
    void pluginSecretWorkspacesAndPlugins()
    {
        DeviceSettings device(iniPath());
        QVERIFY(device.pluginSecretWorkspaces(QStringLiteral("p")).isEmpty());
        QVERIFY(device.pluginsWithSecretNames().isEmpty());

        device.setPluginSecretNames(QStringLiteral("w1"), QStringLiteral("zeta"), {QStringLiteral("a")});
        device.setPluginSecretNames(QStringLiteral("w2"), QStringLiteral("zeta"), {QStringLiteral("b")});
        device.setPluginSecretNames(QStringLiteral("w2"), QStringLiteral("alpha"), {QStringLiteral("c")});
        device.setPluginSecretNames(QStringLiteral("h-0123456789abcdef"), QStringLiteral("mid.dle"),
                                    {QStringLiteral("d")});

        QStringList zeta = device.pluginSecretWorkspaces(QStringLiteral("zeta"));
        zeta.sort();
        QCOMPARE(zeta, (QStringList{QStringLiteral("w1"), QStringLiteral("w2")}));
        QCOMPARE(device.pluginSecretWorkspaces(QStringLiteral("alpha")), QStringList{QStringLiteral("w2")});
        QCOMPARE(device.pluginSecretWorkspaces(QStringLiteral("mid.dle")),
                 QStringList{QStringLiteral("h-0123456789abcdef")});
        QVERIFY(device.pluginSecretWorkspaces(QStringLiteral("none")).isEmpty());
        QCOMPARE(device.pluginsWithSecretNames(),
                 (QStringList{QStringLiteral("alpha"), QStringLiteral("mid.dle"), QStringLiteral("zeta")}));

        // From another instance on the file, and after names are removed.
        device.setPluginSecretNames(QStringLiteral("w1"), QStringLiteral("zeta"), {});
        const DeviceSettings again(iniPath());
        QCOMPARE(again.pluginSecretWorkspaces(QStringLiteral("zeta")), QStringList{QStringLiteral("w2")});
        device.setPluginSecretNames(QStringLiteral("w2"), QStringLiteral("zeta"), {});
        QVERIFY(device.pluginSecretWorkspaces(QStringLiteral("zeta")).isEmpty());
        QCOMPARE(device.pluginsWithSecretNames(), (QStringList{QStringLiteral("alpha"), QStringLiteral("mid.dle")}));
    }
};

QTEST_GUILESS_MAIN(TestDeviceSettings)
#include "tst_device_settings.moc"
