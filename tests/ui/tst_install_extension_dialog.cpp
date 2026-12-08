// Tests InstallExtensionDialog: the folder text, Copy Address puts
// chrome://extensions on the clipboard, Show Folder calls a replaceable
// opener, a folder without manifest.json disables it and says so, and the
// note to move the app from a temporary place.
#include "ui/InstallExtensionDialog.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

namespace {

bool makeManifest(const QString &folder)
{
    QFile file(folder + QStringLiteral("/manifest.json"));
    return file.open(QIODevice::WriteOnly) && file.write("{}") == 2;
}

QPushButton *button(const QDialog &dialog, const QString &name)
{
    return dialog.findChild<QPushButton *>(name);
}

} // namespace

class TestInstallExtensionDialog : public QObject {
    Q_OBJECT

private slots:
    void folderText()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(makeManifest(dir.path()));
        InstallExtensionDialog dialog(dir.path(), false);
        QCOMPARE(dialog.folder(), dir.path());
        QVERIFY(dialog.folderFound());

        auto *path = dialog.findChild<QLineEdit *>(QStringLiteral("extensionFolder"));
        QVERIFY(path);
        QVERIFY(path->isReadOnly());
        QCOMPARE(path->text(), QDir::toNativeSeparators(dir.path()));

        const QString text = dialog.stepsText();
        QVERIFY(text.contains(QStringLiteral("Mirante Pages comes with its Chrome extension. Load it in Chrome once:")));
        QVERIFY(text.contains(QStringLiteral("Developer mode")));
        QVERIFY(text.contains(QStringLiteral("Load unpacked")));
        QVERIFY(text.contains(QDir::toNativeSeparators(dir.path())));
        QVERIFY(text.contains(QStringLiteral("each time it starts")));
        QVERIFY(!text.contains(QStringLiteral("was not found")));
        QVERIFY(!text.contains(QStringLiteral("Move Mirante Pages to Applications")));
    }

    void copyAddress()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        InstallExtensionDialog dialog(dir.path(), false);
        QGuiApplication::clipboard()->setText(QStringLiteral("something else"));
        QPushButton *copy = button(dialog, QStringLiteral("copyAddress"));
        QVERIFY(copy);
        QVERIFY(copy->isEnabled());
        copy->click();
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("chrome://extensions"));
    }

    void showFolderCallsTheOpener()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(makeManifest(dir.path()));
        InstallExtensionDialog dialog(dir.path(), false);
        QStringList opened;
        dialog.setFolderOpener([&opened](const QString &folder) { opened.append(folder); });

        QPushButton *show = button(dialog, QStringLiteral("showFolder"));
        QVERIFY(show);
        QVERIFY(show->isEnabled());
        show->click();
        QCOMPARE(opened, QStringList{dir.path()});
        dialog.showFolder();
        QCOMPARE(opened.size(), 2);
    }

    void missingFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("extension"));
        InstallExtensionDialog dialog(folder, false);
        QVERIFY(!dialog.folderFound());
        QStringList opened;
        dialog.setFolderOpener([&opened](const QString &f) { opened.append(f); });

        QPushButton *show = button(dialog, QStringLiteral("showFolder"));
        QVERIFY(show);
        QVERIFY(!show->isEnabled());
        dialog.showFolder();
        QVERIFY(opened.isEmpty());
        QVERIFY(dialog.stepsText().contains(QStringLiteral(
            "The extension was not found in this folder. In a build from the source code, run task extension.")));

        // A folder that exists but has no manifest.json is missing too.
        QVERIFY(QDir().mkpath(folder));
        InstallExtensionDialog empty(folder, false);
        QVERIFY(!empty.folderFound());
        QVERIFY(!button(empty, QStringLiteral("showFolder"))->isEnabled());
    }

    void temporaryPlace()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(makeManifest(dir.path()));
        InstallExtensionDialog dialog(dir.path(), true);
        const QString text = dialog.stepsText();
        const QString move = QStringLiteral("Move Mirante Pages to Applications first, then open this again.");
        QVERIFY(text.contains(move));
        // It comes before the steps.
        QVERIFY(text.indexOf(move) < text.indexOf(QStringLiteral("Load it in Chrome once")));
    }
};

QTEST_MAIN(TestInstallExtensionDialog)
#include "tst_install_extension_dialog.moc"
