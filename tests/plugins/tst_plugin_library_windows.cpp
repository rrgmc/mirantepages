// Tests PluginLibrary on Windows: a debugging folder reached through a
// directory junction into a workspace folder is refused when added, and
// found inside the workspace when the workspace becomes known later.
#include "../support/Junction.h"
#include "core/DeviceSettings.h"
#include "plugins/PluginLibrary.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

bool writePlugin(const QString &dir, const QString &id)
{
    QDir().mkpath(dir);
    QFile manifest(dir + QStringLiteral("/manifest.json"));
    QFile page(dir + QStringLiteral("/index.html"));
    const QByteArray text = QStringLiteral(R"({"manifestVersion": 1, "id": "%1", "name": "%1", "version": "1.0.0", )"
                                           R"("entry": "index.html"})")
                                .arg(id)
                                .toUtf8();
    return manifest.open(QIODevice::WriteOnly) && manifest.write(text) == text.size()
           && page.open(QIODevice::WriteOnly) && page.write("<p>page</p>") == 11;
}

} // namespace

class TestPluginLibraryWindows : public QObject {
    Q_OBJECT

private slots:
    void debuggingFolderInsideWorkspaceThroughJunction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceSettings settings(dir.filePath(QStringLiteral("settings.ini")));
        settings.setPluginDeveloperMode(true);
        PluginLibrary library(dir.filePath(QStringLiteral("web/plugins.d")), settings, appVersion());

        const QString workspace = dir.filePath(QStringLiteral("workspace"));
        const QString inside = workspace + QStringLiteral("/alpha");
        QVERIFY(writePlugin(inside, QStringLiteral("alpha")));
        const QString junction = dir.filePath(QStringLiteral("alpha-junction"));
        QVERIFY(test::makeJunction(junction, inside));

        library.setKnownWorkspaces({workspace});
        QVERIFY(library.addDebugFolder(junction).contains(QLatin1String("inside a workspace folder")));
        QVERIFY(library.debugFolders().isEmpty());

        // Added while no workspace was known, then found inside one.
        library.setKnownWorkspaces({});
        QCOMPARE(library.addDebugFolder(junction), QString());
        library.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(library.find(QStringLiteral("alpha")).has_value(), 10000);
        QCOMPARE(library.find(QStringLiteral("alpha"))->state, PluginState::Runs);
        library.setKnownWorkspaces({workspace});
        QCOMPARE(library.find(QStringLiteral("alpha"))->state, PluginState::InsideWorkspace);
        QVERIFY(!library.snapshotForLoad(QStringLiteral("alpha")));
    }
};

QTEST_GUILESS_MAIN(TestPluginLibraryWindows)
#include "tst_plugin_library_windows.moc"
