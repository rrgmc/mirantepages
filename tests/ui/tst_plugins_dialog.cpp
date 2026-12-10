// Tests PluginsDialog with a real PluginLibrary on a temporary folder: the
// rows and states of an installed plugin and a debugging folder; Install
// Plugin… through the install dialog; Uninstall, asked first; Add Debugging
// Folder… refusing a folder inside a workspace, and Remove Debugging
// Folder; Pack…; Get New Version; the section "Used by this workspace", whose
// entries' addresses go through openUntrustedUrl; and closing when plugins
// are turned off. File choosers and questions are answered by the test.
#include "core/DeviceSettings.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginPacker.h"
#include "ui/PluginInstallDialog.h"
#include "ui/PluginsDialog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <memory>

using namespace mirantepages;

namespace {

const QString dataDir = QStringLiteral(MP_TEST_DATA_DIR "/plugins");

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.0.0")); }

// Each row's columns, joined by " | ".
QStringList rows(const QTreeWidget *tree)
{
    QStringList result;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        const QTreeWidgetItem *row = tree->topLevelItem(i);
        QStringList columns;
        for (int column = 0; column < tree->columnCount(); ++column)
            columns << row->text(column);
        result << columns.join(QStringLiteral(" | "));
    }
    return result;
}

bool copyFolder(const QString &from, const QString &to)
{
    if (!QDir().mkpath(to))
        return false;
    for (const QString &name : QDir(from).entryList(QDir::Files)) {
        if (!QFile::copy(QDir(from).filePath(name), QDir(to).filePath(name)))
            return false;
    }
    return true;
}

WorkspacePlugin workspacePlugin(const QString &id, const QString &name, const QString &version,
                                const QString &updateUrl = {})
{
    WorkspacePlugin plugin;
    plugin.id = id;
    plugin.name = name;
    plugin.version = version;
    plugin.updateUrl = updateUrl;
    return plugin;
}

} // namespace

class TestPluginsDialog : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<PluginLibrary> library;
    std::unique_ptr<PluginsDialog> dialog;
    QString helloFile;   // hello, packed
    QString minimalDir;  // the minimal plugin's debugging folder, as stored
    QStringList questions;
    bool answer = true;
    QStringList informs;
    QList<QUrl> opened;
    QList<QUrl> untrusted;
    QStringList installTexts;   // the install dialogs' action texts
    bool acceptInstall = true;

    QTreeWidget *pluginRows() const { return dialog->findChild<QTreeWidget *>(QStringLiteral("plugins")); }
    QTreeWidget *useRows() const { return dialog->findChild<QTreeWidget *>(QStringLiteral("workspacePlugins")); }

    void makeDialog(EntityActions *actions = nullptr)
    {
        dialog = std::make_unique<PluginsDialog>(*library, actions,
                                                 [this](const QUrl &url) { untrusted << url; });
        dialog->setConfirm([this](const QString &question) {
            questions << question;
            return answer;
        });
        dialog->setInform([this](const QString &text) { informs << text; });
        dialog->setUrlOpener([this](const QUrl &url) { opened << url; });
        dialog->setChooseFile([this] { return helloFile; });
        dialog->setExec([this](QDialog &shown) {
            auto *install = qobject_cast<PluginInstallDialog *>(&shown);
            if (!install)
                return false;
            installTexts << install->actionText();
            if (acceptInstall)
                install->accept();
            return acceptInstall && install->result() == QDialog::Accepted;
        });
    }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        settings = std::make_unique<DeviceSettings>(dir->filePath(QStringLiteral("settings.ini")));
        library = std::make_unique<PluginLibrary>(dir->filePath(QStringLiteral("plugins.d")), *settings, appVersion());
        library->setEnabled(true);
        QTRY_VERIFY(!library->isReading());
        helloFile = dir->filePath(QStringLiteral("hello.mpplugin"));
        QCOMPARE(plugins::pack(dataDir + QStringLiteral("/hello"), helloFile, appVersion()), QString());
        QCOMPARE(library->addDebugFolder(dataDir + QStringLiteral("/minimal")), QString());
        minimalDir = library->debugFolders().value(0);
        questions.clear();
        answer = true;
        informs.clear();
        opened.clear();
        untrusted.clear();
        installTexts.clear();
        acceptInstall = true;
        makeDialog();
    }

    void cleanup()
    {
        dialog.reset();
        library.reset();
        settings.reset();
        dir.reset();
    }

    void installThenRows()
    {
        QCOMPARE(rows(pluginRows()),
                 QStringList{QStringLiteral("Minimal | minimal | 1.0.0 | Debugging: %1 | Runs")
                                 .arg(QDir::toNativeSeparators(minimalDir))});

        // Cancelled: nothing installed.
        acceptInstall = false;
        dialog->installPlugin();
        QCOMPARE(installTexts, QStringList{QStringLiteral("Install")});
        QVERIFY(!library->find(QStringLiteral("hello")));

        acceptInstall = true;
        dialog->installPlugin();
        QVERIFY(library->find(QStringLiteral("hello")));
        QVERIFY(QFileInfo::exists(dir->filePath(QStringLiteral("plugins.d/hello.mpplugin"))));
        QTRY_COMPARE(rows(pluginRows()),
                     (QStringList{QStringLiteral("Hello | hello | 1.0.0 | Installed | Runs"),
                                  QStringLiteral("Minimal | minimal | 1.0.0 | Debugging: %1 | Runs")
                                      .arg(QDir::toNativeSeparators(minimalDir))}));

        // Again: a reinstall.
        dialog->installPlugin();
        QCOMPARE(installTexts.last(), QStringLiteral("Reinstall 1.0.0"));
        QVERIFY(informs.isEmpty());
    }

    void installRefusedFile()
    {
        const QString broken = dir->filePath(QStringLiteral("broken.mpplugin"));
        QFile file(broken);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not a zip");
        file.close();
        dialog->setChooseFile([broken] { return broken; });
        dialog->installPlugin();
        QCOMPARE(installTexts, QStringList{QString()});
        QVERIFY(!QFileInfo::exists(dir->filePath(QStringLiteral("plugins.d"))));
    }

    void uninstallAsksFirst()
    {
        QCOMPARE(library->install(library->check(helloFile)), QString());
        answer = false;
        dialog->uninstall(QStringLiteral("hello"));
        QCOMPARE(questions.size(), 1);
        QVERIFY(questions.first().startsWith(QStringLiteral("Uninstall Hello?")));
        QVERIFY(library->find(QStringLiteral("hello")));

        answer = true;
        dialog->uninstall(QStringLiteral("hello"));
        QVERIFY(!library->find(QStringLiteral("hello")));
        QVERIFY(!QFileInfo::exists(dir->filePath(QStringLiteral("plugins.d/hello.mpplugin"))));
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 1);

        // A debugging folder is not installed: no question.
        dialog->uninstall(QStringLiteral("minimal"));
        QCOMPARE(questions.size(), 2);
    }

    void debuggingFolders()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString inside = workspace.filePath(QStringLiteral("plugins/other"));
        QVERIFY(copyFolder(dataDir + QStringLiteral("/minimal"), inside));
        library->setKnownWorkspaces({workspace.path()});
        dialog->setChooseFolder([inside] { return inside; });
        dialog->addDebugFolder();
        QCOMPARE(informs.size(), 1);
        QVERIFY(informs.first().contains(QStringLiteral("inside a workspace folder")));
        QCOMPARE(library->debugFolders(), QStringList{minimalDir});

        // Cancelled: nothing.
        dialog->setChooseFolder([] { return QString(); });
        dialog->addDebugFolder();
        QCOMPARE(informs.size(), 1);

        dialog->removeDebugFolder(minimalDir);
        QVERIFY(library->debugFolders().isEmpty());
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 0);
    }

    void packADebuggingFolder()
    {
        const QString target = dir->filePath(QStringLiteral("out/minimal.mpplugin"));
        QVERIFY(QDir().mkpath(QFileInfo(target).path()));
        QString suggested;
        dialog->setChooseTarget([&suggested, target](const QString &offered) {
            suggested = offered;
            return target;
        });
        dialog->pack(minimalDir);
        QCOMPARE(QFileInfo(suggested).fileName(), QStringLiteral("minimal-1.0.0.mpplugin"));
        QVERIFY(QFileInfo::exists(target));
        QCOMPARE(informs, QStringList{QStringLiteral("Packed %1.").arg(QDir::toNativeSeparators(target))});
        QVERIFY(library->check(target).error.isEmpty());
    }

    void buttonsFollowTheSelectedRow()
    {
        QCOMPARE(library->install(library->check(helloFile)), QString());
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 2);
        auto *uninstall = dialog->findChild<QPushButton *>(QStringLiteral("uninstall"));
        auto *pack = dialog->findChild<QPushButton *>(QStringLiteral("pack"));
        auto *getNewVersion = dialog->findChild<QPushButton *>(QStringLiteral("getNewVersion"));
        auto *removeFolder = dialog->findChild<QPushButton *>(QStringLiteral("removeDebugFolder"));
        QVERIFY(uninstall && pack && getNewVersion && removeFolder);
        pluginRows()->setCurrentItem(pluginRows()->topLevelItem(0));   // Hello, installed
        QVERIFY(uninstall->isEnabled());
        QVERIFY(!pack->isEnabled());
        QVERIFY(getNewVersion->isEnabled());
        QVERIFY(!removeFolder->isEnabled());
        pluginRows()->setCurrentItem(pluginRows()->topLevelItem(1));   // Minimal, debugging
        QVERIFY(!uninstall->isEnabled());
        QVERIFY(pack->isEnabled());
        QVERIFY(!getNewVersion->isEnabled());
        QVERIFY(removeFolder->isEnabled());

        // An installed plugin's address opens without a question.
        dialog->getNewVersion(QStringLiteral("hello"));
        QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral("https://example.com/hello/"))});
        QVERIFY(untrusted.isEmpty());
    }

    void workspaceSection()
    {
        QCOMPARE(library->install(library->check(helloFile)), QString());
        library->setWorkspacePlugins({
            workspacePlugin(QStringLiteral("hello"), QStringLiteral("Hello"), QStringLiteral("1.0.0")),
            workspacePlugin(QStringLiteral("clock"), QStringLiteral("<b>Clock</b>"), QStringLiteral("2.0.0"),
                            QStringLiteral("https://example.com/clock/")),
            workspacePlugin(QStringLiteral("minimal"), QStringLiteral("Minimal"), QStringLiteral("1.2.0")),
        });
        QTRY_COMPARE(rows(useRows()), (QStringList{QStringLiteral("Hello | hello | 1.0.0 | Installed"),
                                                   QStringLiteral("<b>Clock</b> | clock | 2.0.0 | Not installed"),
                                                   QStringLiteral("Minimal | minimal | 1.2.0 | Older")}));

        // The synced address goes through openUntrustedUrl; an installed
        // plugin's own address does not.
        dialog->getWorkspaceVersion(QStringLiteral("clock"));
        QCOMPARE(untrusted, QList<QUrl>{QUrl(QStringLiteral("https://example.com/clock/"))});
        dialog->getWorkspaceVersion(QStringLiteral("hello"));
        QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral("https://example.com/hello/"))});
        dialog->getWorkspaceVersion(QStringLiteral("minimal"));
        QCOMPARE(untrusted.size(), 1);
        QCOMPARE(opened.size(), 1);

        // Without EntityActions, Remove from Workspace is hidden.
        auto *remove = dialog->findChild<QPushButton *>(QStringLiteral("removeFromWorkspace"));
        QVERIFY(remove);
        QVERIFY(remove->isHidden());
    }

    void reasonIsPlainText()
    {
        auto *reason = dialog->findChild<QLabel *>(QStringLiteral("pluginReason"));
        QVERIFY(reason);
        QCOMPARE(reason->textFormat(), Qt::PlainText);
    }

    void closesWhenPluginsAreTurnedOff()
    {
        dialog->show();
        QVERIFY(dialog->isVisible());
        library->setEnabled(false);
        QTRY_VERIFY(!dialog->isVisible());
        QCOMPARE(dialog->result(), int(QDialog::Rejected));
    }
};

QTEST_MAIN(TestPluginsDialog)
#include "tst_plugins_dialog.moc"
