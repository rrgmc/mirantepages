// Adapted from mirante-core tests/core/tst_conflict_names.cpp.
// Tests the recognition of conflict copies by the UUID at the start of their
// name, or by the name of workspace.mirantepages.
#include "core/ConflictNames.h"

#include <QTest>

using namespace mirantepages::conflicts;

namespace {

const QString kId = QStringLiteral("3f2b8c1e-4d5a-4e6f-9a7b-1c2d3e4f5a6b");

} // namespace

class TestConflictNames : public QObject
{
    Q_OBJECT

private slots:
    void copies_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("original");

        const QString json = kId + ".json";
        const QString workspace = "workspace.mirantepages";

        // Syncthing: <name>.sync-conflict-<date>-<time>-<device>.<ext>
        QTest::newRow("syncthing json") << kId + ".sync-conflict-20261028-101500-ABCDEFG.json" << json;
        QTest::newRow("syncthing workspace")
            << "workspace.sync-conflict-20261028-101500-ABCDEFG.mirantepages" << workspace;
        QTest::newRow("hand-made test copy") << kId + ".sync-conflict-test.json" << json;

        // OneDrive: <name>-<device>.<ext>
        QTest::newRow("onedrive json") << kId + "-DESKTOP-4F2K9QH.json" << json;
        QTest::newRow("onedrive workspace") << "workspace-DESKTOP-4F2K9QH.mirantepages" << workspace;

        // Dropbox: <name> (<user>'s conflicted copy <date>).<ext>
        QTest::newRow("dropbox json") << kId + " (Rangel's conflicted copy 2026-10-28).json" << json;
        QTest::newRow("dropbox numbered")
            << kId + " (Rangel's conflicted copy 2026-10-28 (1)).json" << json;
        QTest::newRow("dropbox workspace")
            << "workspace (Rangel's conflicted copy 2026-10-28).mirantepages" << workspace;

        // iCloud Drive: <name> <number>.<ext>
        QTest::newRow("icloud json") << kId + " 2.json" << json;
        QTest::newRow("icloud workspace") << "workspace 2.mirantepages" << workspace;

        // Google Drive: <name> (<number>).<ext>
        QTest::newRow("google drive json") << kId + " (1).json" << json;
        QTest::newRow("google drive workspace") << "workspace (1).mirantepages" << workspace;

        // Any other name that starts with a UUID.
        QTest::newRow("double extension") << kId + ".old.json" << json;
        QTest::newRow("other extension") << kId + " copy.png" << kId + ".png";
        QTest::newRow("upper-case id") << kId.toUpper() + " copy.json" << kId.toUpper() + ".json";
    }

    void copies()
    {
        QFETCH(QString, name);
        QFETCH(QString, original);
        QCOMPARE(originalOf(name), original);
    }

    void notCopies_data()
    {
        QTest::addColumn<QString>("name");

        QTest::newRow("entity file") << kId + ".json";
        QTest::newRow("other extension") << kId + ".png";
        QTest::newRow("upper-case extension") << kId + ".JSON";
        QTest::newRow("workspace") << "workspace.mirantepages";
        QTest::newRow("empty") << "";
        QTest::newRow("other json") << "notes.json";
        QTest::newRow("short id") << "3f2b8c1e-4d5a-4e6f-9a7b-1c2d3e4f5a6.json";
        QTest::newRow("id not at start") << "copy of " + kId + ".json";
        QTest::newRow("id without extension") << kId;
        QTest::newRow("copy without extension") << kId + " copy";
        QTest::newRow("other mirantepages file") << "settings.mirantepages";
        QTest::newRow("workspace other extension") << "workspace.json";
        QTest::newRow("mirante workspace") << "workspace.mirante";
        QTest::newRow("mirante workspace copy") << "workspace (copy).mirante";
        QTest::newRow("upper-case workspace") << "Workspace (copy).mirantepages";
    }

    void notCopies()
    {
        QFETCH(QString, name);
        QCOMPARE(originalOf(name), QString());
    }
};

QTEST_GUILESS_MAIN(TestConflictNames)
#include "tst_conflict_names.moc"
