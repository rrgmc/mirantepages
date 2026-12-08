// Adapted from mirante-core tests/core/tst_device_settings.cpp.
//
// Tests DeviceSettings on a temporary INI file: the last workspace, the
// recent list, the window geometry and splitter, the sidebar state, recent
// destinations and open tabs of each workspace, the two page counts, and
// whether the host's registration is off.
#include "core/DeviceSettings.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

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
        QVERIFY(device.windowGeometry().isEmpty());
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
        const QByteArray geometry("\x01\x02\x00\xff geometry", 13);
        const QByteArray splitter("splitter\x00\x7f", 10);
        {
            DeviceSettings device(iniPath());
            device.setWindowGeometry(geometry);
            device.setSplitterState(splitter);
            device.setSidebarShown(false);
        }
        const DeviceSettings device(iniPath());
        QCOMPARE(device.windowGeometry(), geometry);
        QCOMPARE(device.splitterState(), splitter);
        QVERIFY(!device.sidebarShown());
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
        QVERIFY(state.main.tabs.isEmpty());
        QVERIFY(state.main.current.isEmpty());
        QVERIFY(state.main.geometry.isEmpty());
        QVERIFY(state.detached.empty());
        QVERIFY(state.currentItems.isEmpty());
        QVERIFY(device.openTabs(QString()).main.tabs.isEmpty());
    }

    void openTabsKeptWithDetachedWindowsAndCurrentItems()
    {
        const QString workDir = dir->filePath(QStringLiteral("work [1]"));
        OpenTabsState state;
        state.main.tabs = QStringList{QStringLiteral("inbox"), QStringLiteral("tg1"), QStringLiteral("trash")};
        state.main.current = QStringLiteral("tg1");
        WindowTabs first;
        first.tabs = QStringList{QStringLiteral("tg2"), QStringLiteral("tg3")};
        first.current = QStringLiteral("tg3");
        first.geometry = QByteArray("\x01\x00geometry\xff", 11);
        WindowTabs second;
        second.tabs = QStringList{QStringLiteral("tg4")};
        second.current = QStringLiteral("tg4");
        state.detached = {first, second};
        state.currentItems.insert(QStringLiteral("tg1"), QStringLiteral("i1"));
        state.currentItems.insert(QStringLiteral("tg3"), QStringLiteral("i9"));
        state.currentItems.insert(QStringLiteral("odd=id/[x]"), QStringLiteral("i2"));
        {
            DeviceSettings device(iniPath());
            device.setOpenTabs(workDir, state);
        }

        const DeviceSettings device(iniPath());
        const OpenTabsState read = device.openTabs(workDir);
        QCOMPARE(read.main.tabs, state.main.tabs);
        QCOMPARE(read.main.current, state.main.current);
        QVERIFY(read.main.geometry.isEmpty());
        QCOMPARE(read.detached.size(), size_t(2));
        QCOMPARE(read.detached[0].tabs, first.tabs);
        QCOMPARE(read.detached[0].current, first.current);
        QCOMPARE(read.detached[0].geometry, first.geometry);
        QCOMPARE(read.detached[1].tabs, second.tabs);
        QCOMPARE(read.detached[1].current, second.current);
        QVERIFY(read.detached[1].geometry.isEmpty());
        QCOMPARE(read.currentItems, state.currentItems);

        // Another spelling of the path finds the same tabs.
        QCOMPARE(device.openTabs(dir->filePath(QStringLiteral("x/../work [1]/."))).main.tabs, state.main.tabs);
    }

    // Saving fewer windows and items than before leaves nothing of the old ones.
    void openTabsReplaced()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        DeviceSettings device(iniPath());
        OpenTabsState many;
        many.main.tabs = QStringList{QStringLiteral("a"), QStringLiteral("b")};
        many.detached = {WindowTabs{QStringList{QStringLiteral("c")}, QStringLiteral("c"), QByteArray("g")},
                         WindowTabs{QStringList{QStringLiteral("d")}, QStringLiteral("d"), {}}};
        many.currentItems.insert(QStringLiteral("a"), QStringLiteral("i1"));
        many.currentItems.insert(QStringLiteral("c"), QStringLiteral("i2"));
        device.setOpenTabs(workDir, many);

        OpenTabsState few;
        few.main.tabs = QStringList{QStringLiteral("b")};
        few.main.current = QStringLiteral("b");
        few.currentItems.insert(QStringLiteral("b"), QStringLiteral("i3"));
        device.setOpenTabs(workDir, few);

        const OpenTabsState read = device.openTabs(workDir);
        QCOMPARE(read.main.tabs, few.main.tabs);
        QCOMPARE(read.main.current, few.main.current);
        QVERIFY(read.detached.empty());
        QCOMPARE(read.currentItems, few.currentItems);
    }

    void openTabsPerWorkspace()
    {
        const QString workDir = dir->filePath(QStringLiteral("work"));
        const QString homeDir = dir->filePath(QStringLiteral("home"));
        DeviceSettings device(iniPath());
        OpenTabsState work;
        work.main.tabs = QStringList{QStringLiteral("w1")};
        OpenTabsState home;
        home.main.tabs = QStringList{QStringLiteral("h1"), QStringLiteral("h2")};
        home.detached = {WindowTabs{QStringList{QStringLiteral("h3")}, QStringLiteral("h3"), {}}};
        device.setOpenTabs(workDir, work);
        device.setOpenTabs(homeDir, home);
        QCOMPARE(device.openTabs(workDir).main.tabs, work.main.tabs);
        QVERIFY(device.openTabs(workDir).detached.empty());
        QCOMPARE(device.openTabs(homeDir).main.tabs, home.main.tabs);
        QCOMPARE(device.openTabs(homeDir).detached.size(), size_t(1));
        QVERIFY(device.openTabs(dir->filePath(QStringLiteral("other"))).main.tabs.isEmpty());

        // An empty workspace is ignored.
        device.setOpenTabs(QString(), work);
        QVERIFY(device.openTabs(QString()).main.tabs.isEmpty());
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
};

QTEST_GUILESS_MAIN(TestDeviceSettings)
#include "tst_device_settings.moc"
