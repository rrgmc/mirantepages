// Adapted from mirante-core tests/core/tst_device_settings.cpp.
//
// Tests DeviceSettings on a temporary INI file: the last workspace, the
// recent list, the window geometry and splitter, and the sidebar state and
// recent destinations of each workspace.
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
        }
        const DeviceSettings device(iniPath());
        QCOMPARE(device.windowGeometry(), geometry);
        QCOMPARE(device.splitterState(), splitter);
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
};

QTEST_GUILESS_MAIN(TestDeviceSettings)
#include "tst_device_settings.moc"
