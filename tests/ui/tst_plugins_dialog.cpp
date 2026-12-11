// Tests PluginsDialog with a real PluginLibrary on a temporary folder: the
// rows and states of an installed plugin and a debugging folder; Install
// Plugin… through the install dialog; Uninstall, asked first; Add Debugging
// Folder… refusing a folder inside a workspace, a row for each of two
// debugging folders with one id, and Remove Debugging Folder; the debugging
// folders and their buttons hidden without plugin developer mode; Pack…; Get
// New Version; the section "Used by this workspace", whose
// entries' addresses go through openUntrustedUrl; closing when plugins are
// turned off; and, with PluginSecrets over FakeSecretStore, Forget Secrets…,
// rows for kept secrets of plugins not installed, and Uninstall's check box.
// File choosers and questions are answered by the test.
#include "core/DeviceSettings.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginPacker.h"
#include "ui/PluginInstallDialog.h"
#include "ui/PluginsDialog.h"
#include "web/PluginSecrets.h"
#include "../support/FakeSecretStore.h"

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
    std::unique_ptr<FakeSecretStore> store;
    std::unique_ptr<PluginSecrets> secrets;
    std::unique_ptr<PluginsDialog> dialog;
    QString helloFile;   // hello, packed
    QString minimalDir;  // the minimal plugin's debugging folder, as stored
    QStringList questions;
    bool answer = true;
    QStringList checkQuestions;   // "question | check box"
    std::optional<bool> checkAnswer;
    QStringList informs;
    QList<QUrl> opened;
    QList<QUrl> untrusted;
    QStringList installTexts;   // the install dialogs' action texts
    bool acceptInstall = true;

    QTreeWidget *pluginRows() const { return dialog->findChild<QTreeWidget *>(QStringLiteral("plugins")); }
    QTreeWidget *useRows() const { return dialog->findChild<QTreeWidget *>(QStringLiteral("workspacePlugins")); }

    QPushButton *forgetButton() const { return dialog->findChild<QPushButton *>(QStringLiteral("forgetSecrets")); }

    // Keeps a secret for pluginId, as a page would, and waits for it.
    void keepSecret(const QString &pluginId, const QString &workspaceId = QStringLiteral("ws-1"))
    {
        bool done = false;
        QString code;
        secrets->set(workspaceId, pluginId, QStringLiteral("token"), QStringLiteral("abc"), nullptr,
                     [&](const SecretAnswer &result) {
                         code = result.code;
                         done = true;
                     });
        QTRY_VERIFY(done);
        QCOMPARE(code, QString());
    }

    void makeDialog(EntityActions *actions = nullptr, bool withSecrets = true)
    {
        dialog = std::make_unique<PluginsDialog>(*library, withSecrets ? secrets.get() : nullptr, actions,
                                                 [this](const QUrl &url) { untrusted << url; });
        dialog->setConfirm([this](const QString &question) {
            questions << question;
            return answer;
        });
        dialog->setConfirmWithCheck([this](const QString &question, const QString &check) {
            checkQuestions << question + QStringLiteral(" | ") + check;
            return checkAnswer;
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
        settings->setPluginDeveloperMode(true);   // for the debugging folders
        library = std::make_unique<PluginLibrary>(dir->filePath(QStringLiteral("plugins.d")), *settings, appVersion());
        library->setEnabled(true);
        QTRY_VERIFY(!library->isReading());
        store = std::make_unique<FakeSecretStore>();
        secrets = std::make_unique<PluginSecrets>(*store, *settings);
        helloFile = dir->filePath(QStringLiteral("hello.mpplugin"));
        QCOMPARE(plugins::pack(dataDir + QStringLiteral("/hello"), helloFile, appVersion()), QString());
        QCOMPARE(library->addDebugFolder(dataDir + QStringLiteral("/minimal")), QString());
        minimalDir = library->debugFolders().value(0);
        questions.clear();
        answer = true;
        checkQuestions.clear();
        checkAnswer.reset();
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
        secrets.reset();
        store.reset();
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

    void duplicateFoldersHaveARowEach()
    {
        const QString copy = dir->filePath(QStringLiteral("copy/minimal"));
        QVERIFY(copyFolder(dataDir + QStringLiteral("/minimal"), copy));
        dialog->setChooseFolder([copy] { return copy; });
        dialog->addDebugFolder();
        QVERIFY(informs.isEmpty());
        const QString copyStored = library->debugFolders().value(1);
        QCOMPARE(library->find(QStringLiteral("minimal"))->state, PluginState::Duplicate);

        // One row per folder, each with its own folder and the duplicate's
        // state.
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 2);
        const QStringList shown = rows(pluginRows());
        const auto rowOf = [&shown](const QString &folder) {
            for (int i = 0; i < shown.size(); ++i) {
                if (shown.at(i).contains(QStringLiteral("Debugging: ") + QDir::toNativeSeparators(folder)))
                    return i;
            }
            return -1;
        };
        const int first = rowOf(minimalDir);
        const int second = rowOf(copyStored);
        QVERIFY(first >= 0 && second >= 0 && first != second);
        QVERIFY(shown.at(first).endsWith(QStringLiteral("Duplicate")));
        QVERIFY(shown.at(second).endsWith(QStringLiteral("Duplicate")));

        // Remove Debugging Folder removes the selected row's folder.
        auto *removeFolder = dialog->findChild<QPushButton *>(QStringLiteral("removeDebugFolder"));
        QVERIFY(removeFolder);
        pluginRows()->setCurrentItem(pluginRows()->topLevelItem(second));
        QVERIFY(removeFolder->isEnabled());
        removeFolder->click();
        QCOMPARE(library->debugFolders(), QStringList{minimalDir});
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 1);
        QCOMPARE(library->find(QStringLiteral("minimal"))->state, PluginState::Runs);
    }

    // Off, the debugging folder's buttons are hidden and its row is gone;
    // on again, they come back (decision 0079).
    void developerModeHidesDebuggingFolders()
    {
        auto *addFolder = dialog->findChild<QPushButton *>(QStringLiteral("addDebugFolder"));
        auto *removeFolder = dialog->findChild<QPushButton *>(QStringLiteral("removeDebugFolder"));
        auto *pack = dialog->findChild<QPushButton *>(QStringLiteral("pack"));
        QVERIFY(addFolder && removeFolder && pack);
        QVERIFY(!addFolder->isHidden() && !removeFolder->isHidden() && !pack->isHidden());
        QCOMPARE(pluginRows()->topLevelItemCount(), 1);

        library->setDeveloperMode(false);
        QTRY_VERIFY(addFolder->isHidden());
        QVERIFY(removeFolder->isHidden());
        QVERIFY(pack->isHidden());
        QCOMPARE(pluginRows()->topLevelItemCount(), 0);
        QCOMPARE(library->debugFolders(), QStringList{minimalDir});

        library->setDeveloperMode(true);
        QTRY_VERIFY(!addFolder->isHidden());
        QVERIFY(!removeFolder->isHidden() && !pack->isHidden());
        QCOMPARE(pluginRows()->topLevelItemCount(), 1);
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

    void forgetSecretsHiddenWithoutService()
    {
        makeDialog(nullptr, false);
        QVERIFY(forgetButton());
        QVERIFY(forgetButton()->isHidden());
        QCOMPARE(pluginRows()->topLevelItemCount(), 1);

        // Uninstall never offers the box.
        QCOMPARE(library->install(library->check(helloFile)), QString());
        dialog->uninstall(QStringLiteral("hello"));
        QCOMPARE(questions.size(), 1);
        QVERIFY(checkQuestions.isEmpty());
        QVERIFY(!library->find(QStringLiteral("hello")));
    }

    void forgetSecretsFollowsKeptSecrets()
    {
        QCOMPARE(library->install(library->check(helloFile)), QString());
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 2);
        QVERIFY(!forgetButton()->isHidden());
        pluginRows()->setCurrentItem(pluginRows()->topLevelItem(0));   // Hello
        QVERIFY(!forgetButton()->isEnabled());

        // Without kept secrets: nothing asked, nothing done.
        dialog->forgetSecrets(QStringLiteral("hello"));
        QVERIFY(questions.isEmpty());

        keepSecret(QStringLiteral("hello"));
        keepSecret(QStringLiteral("hello"), QStringLiteral("ws-2"));
        QTRY_VERIFY(forgetButton()->isEnabled());

        // Cancelled: kept.
        answer = false;
        dialog->forgetSecrets(QStringLiteral("hello"));
        QCOMPARE(questions,
                 QStringList{QStringLiteral("Forget the secrets that Hello keeps on this computer, for every "
                                            "workspace? It will ask for them again.")});
        QVERIFY(secrets->hasSecrets(QStringLiteral("hello")));

        answer = true;
        dialog->forgetSecrets(QStringLiteral("hello"));
        QTRY_VERIFY(!secrets->hasSecrets(QStringLiteral("hello")));
        QVERIFY(store->values.isEmpty());
        QTRY_VERIFY(!forgetButton()->isEnabled());
        QVERIFY(informs.isEmpty());
        QVERIFY(library->find(QStringLiteral("hello")));
    }

    void rowForKeptSecretsOfAPluginNotInstalled()
    {
        keepSecret(QStringLiteral("gone"));
        QTRY_COMPARE(rows(pluginRows()),
                     (QStringList{QStringLiteral("Minimal | minimal | 1.0.0 | Debugging: %1 | Runs")
                                      .arg(QDir::toNativeSeparators(minimalDir)),
                                  QStringLiteral("gone | gone |  |  | Not installed; secrets kept")}));
        pluginRows()->setCurrentItem(pluginRows()->topLevelItem(1));
        QVERIFY(forgetButton()->isEnabled());
        for (const QString &name : {QStringLiteral("getNewVersion"), QStringLiteral("uninstall"),
                                    QStringLiteral("showInFolder"), QStringLiteral("pack"),
                                    QStringLiteral("removeDebugFolder")})
            QVERIFY2(!dialog->findChild<QPushButton *>(name)->isEnabled(), qPrintable(name));
        auto *reason = dialog->findChild<QLabel *>(QStringLiteral("pluginReason"));
        QVERIFY(reason->isHidden());

        // Its button acts on it, named by its id; the row goes once forgotten.
        forgetButton()->click();
        QCOMPARE(questions.size(), 1);
        QVERIFY(questions.first().startsWith(QStringLiteral("Forget the secrets that gone keeps")));
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 1);
        QVERIFY(secrets->pluginsWithSecrets().isEmpty());
    }

    void uninstallWithKeptSecrets()
    {
        const QString question =
            QStringLiteral("Uninstall Hello? Items that use it keep their data, and show that it is not installed.");
        QCOMPARE(library->install(library->check(helloFile)), QString());
        keepSecret(QStringLiteral("hello"));

        // Cancelled: nothing changes.
        checkAnswer.reset();
        dialog->uninstall(QStringLiteral("hello"));
        QCOMPARE(checkQuestions,
                 QStringList{question + QStringLiteral(" | Also forget its secrets on this computer")});
        QVERIFY(questions.isEmpty());
        QVERIFY(library->find(QStringLiteral("hello")));

        // The box off: uninstalled, secrets kept, and its row stays.
        checkAnswer = false;
        dialog->uninstall(QStringLiteral("hello"));
        QVERIFY(!library->find(QStringLiteral("hello")));
        QVERIFY(secrets->hasSecrets(QStringLiteral("hello")));
        QTRY_VERIFY(rows(pluginRows()).contains(QStringLiteral("hello | hello |  |  | Not installed; secrets kept")));

        // The box on: forgotten after the uninstall.
        QCOMPARE(library->install(library->check(helloFile)), QString());
        checkAnswer = true;
        dialog->uninstall(QStringLiteral("hello"));
        QCOMPARE(checkQuestions.size(), 3);
        QVERIFY(!library->find(QStringLiteral("hello")));
        QTRY_VERIFY(!secrets->hasSecrets(QStringLiteral("hello")));
        QVERIFY(store->values.isEmpty());
        QTRY_COMPARE(pluginRows()->topLevelItemCount(), 1);
        QVERIFY(informs.isEmpty());
        QVERIFY(questions.isEmpty());
    }

    void forgetErrorIsShown()
    {
        keepSecret(QStringLiteral("gone"));
        store->unavailable = true;
        dialog->forgetSecrets(QStringLiteral("gone"));
        QTRY_COMPARE(informs.size(), 1);
        QCOMPARE(informs.first(),
                 QStringLiteral("The system's key store cannot be used now. Nothing more was forgotten."));
        QVERIFY(secrets->hasSecrets(QStringLiteral("gone")));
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
