// Tests PluginLibrary: while off nothing is read and every query gives
// nothing; turning it on reads plugins.d on its threads; a read that
// finishes after turning it off is dropped; files whose name is not their id
// are refused and other files ignored; check() and install() by version;
// uninstall(); debugging folders replacing installed plugins, duplicates and
// folders inside a workspace, also through a link; snapshotForLoad() reading
// a debugging folder again; the workspace's list; and the used() signal.
#include "core/DeviceSettings.h"
#include "core/Entities.h"
#include "plugins/PluginArchive.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginPacker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

// Generous, as the reads run on other threads of a busy machine.
constexpr int kTimeout = 10000;

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// A plugin folder in dir; its page names its version, so two versions
// differ.
bool writePlugin(const QString &dir, const QString &id, const QString &version, const QString &name = {},
                 int manifestVersion = 1)
{
    const QString manifest =
        QStringLiteral(R"({"manifestVersion": %1, "id": "%2", "name": "%3", "version": "%4", "entry": "index.html"})")
            .arg(manifestVersion)
            .arg(id, name.isEmpty() ? id : name, version);
    return writeFile(dir + QStringLiteral("/manifest.json"), manifest.toUtf8())
           && writeFile(dir + QStringLiteral("/index.html"), (QStringLiteral("<p>%1 %2</p>").arg(id, version)).toUtf8());
}

WorkspacePlugin listed(const QString &id, const QString &version)
{
    WorkspacePlugin plugin;
    plugin.id = id;
    plugin.name = id;
    plugin.version = version;
    return plugin;
}

} // namespace

class TestPluginLibrary : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<PluginLibrary> library;

    QString pluginsDir() const { return dir->filePath(QStringLiteral("web/plugins.d")); }

    // A plugin folder under src/, made once per id and version.
    QString source(const QString &id, const QString &version, const QString &name = {})
    {
        const QString folder = dir->filePath(QStringLiteral("src/%1-%2").arg(id, version));
        if (!QFileInfo::exists(folder) && !writePlugin(folder, id, version, name))
            qFatal("cannot write a plugin");
        return folder;
    }

    // A packed plugin file, outside plugins.d.
    QString packed(const QString &id, const QString &version, const QString &name = {})
    {
        const QString target = dir->filePath(QStringLiteral("files/%1-%2.mpplugin").arg(id, version));
        QDir().mkpath(QFileInfo(target).absolutePath());
        if (!plugins::pack(source(id, version, name), target, appVersion()).isEmpty())
            qFatal("cannot pack a plugin");
        return target;
    }

    // A packed plugin put straight into plugins.d under fileName.
    void putInstalled(const QString &id, const QString &version, const QString &fileName = {},
                      const QString &name = {})
    {
        QDir().mkpath(pluginsDir());
        const QString target = pluginsDir() + u'/' + (fileName.isEmpty() ? id + QStringLiteral(".mpplugin") : fileName);
        if (!plugins::pack(source(id, version, name), target, appVersion()).isEmpty())
            qFatal("cannot pack a plugin");
    }

    bool enableAndWait()
    {
        library->setEnabled(true);
        return QTest::qWaitFor([this] { return !library->isReading(); }, kTimeout);
    }

    bool install(const QString &file)
    {
        const InstallCheck checked = library->check(file);
        if (!checked.error.isEmpty())
            return false;
        return library->install(checked).isEmpty();
    }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        settings = std::make_unique<DeviceSettings>(dir->filePath(QStringLiteral("settings.ini")));
        settings->setPluginDeveloperMode(true);   // for the debugging folders
        library = std::make_unique<PluginLibrary>(pluginsDir(), *settings, appVersion());
    }

    void cleanup()
    {
        library.reset();
        settings.reset();
        dir.reset();
    }

    void offReadsNothing()
    {
        putInstalled(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        const QString debugging = source(QStringLiteral("beta"), QStringLiteral("1.0.0"));
        settings->setDebugPluginFolders({debugging});
        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("2.0.0"))});

        QVERIFY(!library->isEnabled());
        QVERIFY(!library->isReading());
        QVERIFY(library->all().empty());
        QVERIFY(!library->find(QStringLiteral("alpha")));
        QVERIFY(!library->find(QStringLiteral("beta")));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("alpha")));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("beta")));
        QVERIFY(!library->served(QStringLiteral("alpha")));
        QVERIFY(library->workspaceUses().empty());
        QVERIFY(!library->newerInWorkspace(QStringLiteral("alpha")));
        QCOMPARE(library->debugFolders(), QStringList{debugging});

        const InstallCheck checked = library->check(packed(QStringLiteral("gamma"), QStringLiteral("1.0.0")));
        QVERIFY(checked.error.isEmpty());
        QVERIFY(!library->install(checked).isEmpty());
        QVERIFY(!QFileInfo::exists(pluginsDir() + QStringLiteral("/gamma.mpplugin")));
    }

    void readsInstalledFiles()
    {
        putInstalled(QStringLiteral("beta"), QStringLiteral("1.0.0"), {}, QStringLiteral("Beta"));
        putInstalled(QStringLiteral("alpha"), QStringLiteral("2.0.0"), {}, QStringLiteral("Alpha"));
        QSignalSpy changed(library.get(), &PluginLibrary::changed);

        library->setEnabled(true);
        QVERIFY(library->isEnabled());
        // The files are read on other threads, and the results come back
        // through the event loop.
        QVERIFY(library->isReading());
        QTRY_VERIFY_WITH_TIMEOUT(!library->isReading(), kTimeout);
        QVERIFY(changed.count() >= 2);

        const std::vector<PluginEntry> all = library->all();
        QCOMPARE(all.size(), size_t(2));
        QCOMPARE(all.at(0).id, QStringLiteral("alpha"));
        QCOMPARE(all.at(1).id, QStringLiteral("beta"));
        for (const PluginEntry &entry : all) {
            QCOMPARE(entry.state, PluginState::Runs);
            QVERIFY(entry.snapshot);
            QCOMPARE(entry.installed, entry.snapshot);
            QCOMPARE(entry.snapshot->source, PluginSnapshot::Source::Installed);
            QVERIFY(pluginStateReason(entry).isEmpty());
        }
        QCOMPARE(library->find(QStringLiteral("alpha"))->snapshot->manifest.version.toString(), QStringLiteral("2.0.0"));
    }

    void onOffOn()
    {
        putInstalled(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QVERIFY(enableAndWait());
        QCOMPARE(library->all().size(), size_t(1));

        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        library->setEnabled(false);
        QCOMPARE(changed.count(), 1);
        QVERIFY(library->all().empty());
        QVERIFY(!library->find(QStringLiteral("alpha")));

        QVERIFY(enableAndWait());
        QCOMPARE(library->all().size(), size_t(1));
        QVERIFY(library->snapshotForLoad(QStringLiteral("alpha")));
    }

    void readFinishingAfterOffIsDropped()
    {
        putInstalled(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        putInstalled(QStringLiteral("beta"), QStringLiteral("1.0.0"));
        library->setEnabled(true);
        QVERIFY(library->isReading());
        library->setEnabled(false);
        QVERIFY(!library->isReading());

        // Long enough for the reads to finish and post their results.
        QTest::qWait(500);
        QVERIFY(library->all().empty());
        QVERIFY(!library->isReading());

        QVERIFY(enableAndWait());
        QCOMPARE(library->all().size(), size_t(2));
    }

    void destroyedWhileReading()
    {
        putInstalled(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        library->setEnabled(true);
        library.reset();
        QTest::qWait(100);
    }

    void fileNameNotIdRefused()
    {
        putInstalled(QStringLiteral("hello"), QStringLiteral("1.0.0"), QStringLiteral("other.mpplugin"));
        QVERIFY(enableAndWait());
        QVERIFY(!library->find(QStringLiteral("hello")));
        const std::optional<PluginEntry> entry = library->find(QStringLiteral("other"));
        QVERIFY(entry);
        QCOMPARE(entry->state, PluginState::Refused);
        QVERIFY2(pluginStateReason(*entry).contains(QLatin1String("hello.mpplugin")),
                 qPrintable(pluginStateReason(*entry)));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("other")));

        // It can still be uninstalled by the id its row shows.
        QCOMPARE(library->uninstall(QStringLiteral("other")), QString());
        QVERIFY(!QFileInfo::exists(pluginsDir() + QStringLiteral("/other.mpplugin")));
        QVERIFY(library->all().empty());
    }

    void brokenFileRefused()
    {
        QVERIFY(writeFile(pluginsDir() + QStringLiteral("/broken.mpplugin"), "not a zip"));
        QVERIFY(enableAndWait());
        const std::optional<PluginEntry> entry = library->find(QStringLiteral("broken"));
        QVERIFY(entry);
        QCOMPARE(entry->state, PluginState::Refused);
        QVERIFY(!pluginStateReason(*entry).isEmpty());
    }

    void otherFilesIgnored()
    {
        putInstalled(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QVERIFY(writeFile(pluginsDir() + QStringLiteral("/notes.txt"), "x"));
        QVERIFY(writeFile(pluginsDir() + QStringLiteral("/beta.zip"), "x"));
        QVERIFY(writeFile(pluginsDir() + QStringLiteral("/gamma.mpplugin.part"), "x"));
        QVERIFY(QDir(pluginsDir()).mkdir(QStringLiteral("delta.mpplugin")));
        QVERIFY(enableAndWait());
        QCOMPARE(library->all().size(), size_t(1));
        QCOMPARE(library->all().front().id, QStringLiteral("alpha"));
    }

    void checkGivesTheAction()
    {
        QVERIFY(enableAndWait());
        InstallCheck checked = library->check(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0")));
        QVERIFY2(checked.error.isEmpty(), qPrintable(checked.error));
        QCOMPARE(checked.action, InstallCheck::Action::Install);
        QVERIFY(!checked.installedVersion);
        QCOMPARE(library->install(checked), QString());

        checked = library->check(packed(QStringLiteral("alpha"), QStringLiteral("1.1.0")));
        QCOMPARE(checked.action, InstallCheck::Action::Update);
        QCOMPARE(checked.installedVersion->toString(), QStringLiteral("1.0.0"));

        checked = library->check(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0")));
        QCOMPARE(checked.action, InstallCheck::Action::Reinstall);

        checked = library->check(packed(QStringLiteral("alpha"), QStringLiteral("0.9.0")));
        QCOMPARE(checked.action, InstallCheck::Action::Downgrade);
        QCOMPARE(checked.installedVersion->toString(), QStringLiteral("1.0.0"));
    }

    void installWritesTheBytesChecked()
    {
        QVERIFY(enableAndWait());
        const QString file = packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        const InstallCheck checked = library->check(file);
        QVERIFY2(checked.error.isEmpty(), qPrintable(checked.error));
        const QByteArray bytes = readAll(file);
        QCOMPARE(checked.snapshot->bytes, bytes);

        // Changed after the check: the checked bytes are installed.
        QVERIFY(QFile::remove(file));
        QVERIFY(QFile::copy(packed(QStringLiteral("alpha"), QStringLiteral("9.0.0")), file));

        QStringList emitted;
        connect(library.get(), &PluginLibrary::changed, this, [&] { emitted.append(QStringLiteral("changed")); });
        connect(library.get(), &PluginLibrary::used, this, [&](const QString &id, const PluginSnapshotPtr &running) {
            emitted.append(QStringLiteral("used ") + id + u' ' + running->manifest.version.toString());
        });
        QVERIFY(!QFileInfo::exists(pluginsDir()));
        QCOMPARE(library->install(checked), QString());
        QCOMPARE(emitted, (QStringList{QStringLiteral("changed"), QStringLiteral("used alpha 1.0.0")}));

        const QString installed = pluginsDir() + QStringLiteral("/alpha.mpplugin");
        QCOMPARE(readAll(installed), bytes);
        const std::optional<PluginEntry> entry = library->find(QStringLiteral("alpha"));
        QVERIFY(entry);
        QCOMPARE(entry->state, PluginState::Runs);
        QCOMPARE(entry->snapshot->path, installed);
        QCOMPARE(entry->snapshot->manifest.version.toString(), QStringLiteral("1.0.0"));
        QCOMPARE(library->snapshotForLoad(QStringLiteral("alpha")), entry->snapshot);
    }

    void refusedFileCannotBeInstalled()
    {
        QVERIFY(enableAndWait());
        const QString file = dir->filePath(QStringLiteral("broken.mpplugin"));
        QVERIFY(writeFile(file, "not a zip"));
        const InstallCheck checked = library->check(file);
        QVERIFY(!checked.error.isEmpty());
        QVERIFY(!library->install(checked).isEmpty());
        QVERIFY(!QFileInfo::exists(pluginsDir()));

        // A file over 20 MB is refused from its size.
        QFile large(dir->filePath(QStringLiteral("large.mpplugin")));
        QVERIFY(large.open(QIODevice::WriteOnly));
        QVERIFY(large.resize(plugins::kMaxArchiveBytes + 1));
        large.close();
        QVERIFY(library->check(large.fileName()).error.contains(QLatin1String("20 MB")));
    }

    void uninstallRemovesTheFile()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        const QString installed = pluginsDir() + QStringLiteral("/alpha.mpplugin");
        QVERIFY(QFileInfo::exists(installed));

        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        QCOMPARE(library->uninstall(QStringLiteral("alpha")), QString());
        QCOMPARE(changed.count(), 1);
        QVERIFY(!QFileInfo::exists(installed));
        QVERIFY(!library->find(QStringLiteral("alpha")));
        QVERIFY(!library->served(QStringLiteral("alpha")));

        QVERIFY(!library->uninstall(QStringLiteral("alpha")).isEmpty());
        // An id never reaches a file outside plugins.d.
        const QString keep = dir->filePath(QStringLiteral("web/keep.mpplugin"));
        QVERIFY(writeFile(keep, "x"));
        QVERIFY(!library->uninstall(QStringLiteral("../keep")).isEmpty());
        QVERIFY(QFileInfo::exists(keep));
    }

    // Off, debugging folders stay in the settings but are not read: the
    // installed plugin runs, a folder cannot be added, and turning the mode
    // on brings the folders back (decision 0079).
    void developerModeOff()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        const QString folder = source(QStringLiteral("alpha"), QStringLiteral("2.0.0"));
        QCOMPARE(library->addDebugFolder(folder), QString());
        QCOMPARE(library->find(QStringLiteral("alpha"))->snapshot->source, PluginSnapshot::Source::Debugging);

        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        library->setDeveloperMode(false);
        QVERIFY(!library->isDeveloperMode());
        QVERIFY(!settings->pluginDeveloperMode());
        QCOMPARE(changed.count(), 1);
        std::optional<PluginEntry> entry = library->find(QStringLiteral("alpha"));
        QCOMPARE(entry->state, PluginState::Runs);
        QCOMPARE(entry->snapshot->source, PluginSnapshot::Source::Installed);
        QCOMPARE(library->snapshotForLoad(QStringLiteral("alpha"))->source, PluginSnapshot::Source::Installed);
        QCOMPARE(library->debugFolders(), QStringList{folder});
        QVERIFY(library->addDebugFolder(source(QStringLiteral("beta"), QStringLiteral("1.0.0")))
                    .contains(QLatin1String("developer mode")));
        QCOMPARE(library->debugFolders(), QStringList{folder});

        // A new library reads the mode from the settings.
        PluginLibrary again(pluginsDir(), *settings, appVersion());
        QVERIFY(!again.isDeveloperMode());

        library->setDeveloperMode(true);
        QVERIFY(settings->pluginDeveloperMode());
        QCOMPARE(library->find(QStringLiteral("alpha"))->snapshot->source, PluginSnapshot::Source::Debugging);
    }

    void debuggingFolderReplacesInstalled()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        const QString first = source(QStringLiteral("alpha"), QStringLiteral("2.0.0"));
        QCOMPARE(library->addDebugFolder(first), QString());
        QCOMPARE(library->debugFolders(), QStringList{first});

        std::optional<PluginEntry> entry = library->find(QStringLiteral("alpha"));
        QVERIFY(entry);
        QCOMPARE(entry->state, PluginState::Runs);
        QCOMPARE(entry->snapshot->source, PluginSnapshot::Source::Debugging);
        QCOMPARE(entry->snapshot->manifest.version.toString(), QStringLiteral("2.0.0"));
        QVERIFY(entry->installed);
        QCOMPARE(entry->installed->manifest.version.toString(), QStringLiteral("1.0.0"));
        QCOMPARE(library->all().size(), size_t(1));

        // Two debugging folders with one id: neither runs.
        const QString second = source(QStringLiteral("alpha"), QStringLiteral("3.0.0"));
        QCOMPARE(library->addDebugFolder(second), QString());
        entry = library->find(QStringLiteral("alpha"));
        QCOMPARE(entry->state, PluginState::Duplicate);
        QCOMPARE(entry->duplicates.size(), 2);
        QVERIFY(pluginStateReason(*entry).contains(QLatin1String("Two debugging folders")));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("alpha")));
        QVERIFY(!library->served(QStringLiteral("alpha")));

        library->removeDebugFolder(second);
        QCOMPARE(library->debugFolders(), QStringList{first});
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);
        library->removeDebugFolder(first);
        entry = library->find(QStringLiteral("alpha"));
        QCOMPARE(entry->snapshot->source, PluginSnapshot::Source::Installed);
        QVERIFY(library->debugFolders().isEmpty());
    }

    void addDebugFolderRefusals()
    {
        QVERIFY(enableAndWait());
        const QString workspace = dir->filePath(QStringLiteral("workspace"));
        QVERIFY(QDir().mkpath(workspace));
        library->setKnownWorkspaces({workspace});

        QVERIFY(!library->addDebugFolder(dir->filePath(QStringLiteral("missing"))).isEmpty());

        const QString inside = workspace + QStringLiteral("/plugins/alpha");
        QVERIFY(writePlugin(inside, QStringLiteral("alpha"), QStringLiteral("1.0.0")));
        const QString error = library->addDebugFolder(inside);
        QVERIFY2(error.contains(QLatin1String("inside a workspace folder")), qPrintable(error));
        // The workspace folder itself, too.
        QVERIFY(library->addDebugFolder(workspace).contains(QLatin1String("inside a workspace folder")));

        const QString outside = source(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QCOMPARE(library->addDebugFolder(outside), QString());
        QVERIFY(!library->addDebugFolder(outside).isEmpty());
        QVERIFY(!library->addDebugFolder(outside + QStringLiteral("/../") + QFileInfo(outside).fileName()).isEmpty());
        QCOMPARE(library->debugFolders(), QStringList{outside});
    }

    void addedWhileOffIsKept()
    {
        const QString folder = source(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QCOMPARE(library->addDebugFolder(folder), QString());
        QVERIFY(library->all().empty());
        QCOMPARE(library->debugFolders(), QStringList{folder});
        QVERIFY(enableAndWait());
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);
    }

    void debuggingFolderInsideWorkspace()
    {
        QVERIFY(enableAndWait());
        const QString folder = source(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QCOMPARE(library->addDebugFolder(folder), QString());

        const QString workspace = dir->filePath(QStringLiteral("workspace"));
        QVERIFY(QDir().mkpath(workspace));
        library->setKnownWorkspaces({workspace});
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);

        // The folder's parent becomes a workspace.
        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        library->setKnownWorkspaces({workspace, dir->filePath(QStringLiteral("src"))});
        QCOMPARE(changed.count(), 1);
        const std::optional<PluginEntry> entry = library->find(QStringLiteral("alpha"));
        QCOMPARE(entry->state, PluginState::InsideWorkspace);
        QVERIFY(pluginStateReason(*entry).contains(QLatin1String("inside a workspace folder")));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("alpha")));

        library->setKnownWorkspaces({workspace});
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);
        QVERIFY(library->snapshotForLoad(QStringLiteral("alpha")));
    }

    void debuggingFolderInsideWorkspaceThroughLink()
    {
        QVERIFY(enableAndWait());
        const QString workspace = dir->filePath(QStringLiteral("workspace"));
        const QString inside = workspace + QStringLiteral("/alpha");
        QVERIFY(writePlugin(inside, QStringLiteral("alpha"), QStringLiteral("1.0.0")));
        const QString link = dir->filePath(QStringLiteral("alpha-link.lnk"));
        if (!QFile::link(inside, link))
            QSKIP("Links to folders cannot be made here.");
        // On Windows, QFile::link() makes a shortcut, which is refused.
        if (QFileInfo(link).isShortcut()) {
            QVERIFY(library->addDebugFolder(link).contains(QLatin1String("is a shortcut")));
            QVERIFY(library->debugFolders().isEmpty());
            return;
        }
        if (QFileInfo(link).canonicalFilePath() != QFileInfo(inside).canonicalFilePath())
            QSKIP("Links to folders cannot be followed here.");

        library->setKnownWorkspaces({workspace});
        QVERIFY(library->addDebugFolder(link).contains(QLatin1String("inside a workspace folder")));

        // Added while no workspace was known, then found inside one.
        library->setKnownWorkspaces({});
        QCOMPARE(library->addDebugFolder(link), QString());
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);
        library->setKnownWorkspaces({workspace});
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::InsideWorkspace);

        // The link now leads outside: the next load runs it again.
        QVERIFY(QFile::remove(link));
        QVERIFY(QFile::link(source(QStringLiteral("alpha"), QStringLiteral("1.0.0")), link));
        QVERIFY(library->snapshotForLoad(QStringLiteral("alpha")));
        QCOMPARE(library->find(QStringLiteral("alpha"))->state, PluginState::Runs);
    }

    void snapshotForLoadReadsDebuggingFoldersAgain()
    {
        QVERIFY(enableAndWait());
        const QString folder = source(QStringLiteral("alpha"), QStringLiteral("1.0.0"));
        QCOMPARE(library->addDebugFolder(folder), QString());

        const PluginSnapshotPtr first = library->snapshotForLoad(QStringLiteral("alpha"));
        QVERIFY(first);
        QCOMPARE(library->served(QStringLiteral("alpha")), first);

        // Unchanged files: the same snapshot, and no change.
        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        QCOMPARE(library->snapshotForLoad(QStringLiteral("alpha")), first);
        QCOMPARE(changed.count(), 0);

        QVERIFY(writeFile(folder + QStringLiteral("/index.html"), "<p>edited</p>"));
        const PluginSnapshotPtr second = library->snapshotForLoad(QStringLiteral("alpha"));
        QVERIFY(second);
        QVERIFY(second != first);
        QCOMPARE(second->files.at(QStringLiteral("index.html")), QByteArray("<p>edited</p>"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(library->served(QStringLiteral("alpha")), second);
        QCOMPARE(library->find(QStringLiteral("alpha"))->snapshot, second);
    }

    void servedKeepsWhatWasGivenOut()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        const PluginSnapshotPtr loaded = library->snapshotForLoad(QStringLiteral("alpha"));
        QVERIFY(loaded);

        // A new version installed: pages still loaded from the old snapshot
        // are served from it until they load again.
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.1.0"))));
        QCOMPARE(library->served(QStringLiteral("alpha")), loaded);
        const PluginSnapshotPtr reloaded = library->snapshotForLoad(QStringLiteral("alpha"));
        QCOMPARE(reloaded->manifest.version.toString(), QStringLiteral("1.1.0"));
        QCOMPARE(library->served(QStringLiteral("alpha")), reloaded);

        // Never given out: the one that runs.
        QVERIFY(install(packed(QStringLiteral("beta"), QStringLiteral("1.0.0"))));
        QCOMPARE(library->served(QStringLiteral("beta")), library->find(QStringLiteral("beta"))->snapshot);
    }

    void refusedDebuggingFolderFixed()
    {
        QVERIFY(enableAndWait());
        const QString folder = dir->filePath(QStringLiteral("fixme"));
        QVERIFY(writePlugin(folder, QStringLiteral("fixme"), QStringLiteral("1.0.0"), {}, 2));
        QCOMPARE(library->addDebugFolder(folder), QString());
        std::optional<PluginEntry> entry = library->find(QStringLiteral("fixme"));
        QVERIFY(entry);
        QCOMPARE(entry->state, PluginState::Refused);
        QVERIFY(pluginStateReason(*entry).contains(QLatin1String("made for a newer Mirante Pages")));
        QVERIFY(!library->snapshotForLoad(QStringLiteral("fixme")));

        QVERIFY(writePlugin(folder, QStringLiteral("fixme"), QStringLiteral("1.0.0")));
        QVERIFY(library->snapshotForLoad(QStringLiteral("fixme")));
        QCOMPARE(library->find(QStringLiteral("fixme"))->state, PluginState::Runs);
    }

    void workspaceUses()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        QCOMPARE(library->addDebugFolder(source(QStringLiteral("gamma"), QStringLiteral("1.0.0"))), QString());

        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("1.0.0")),
                                      listed(QStringLiteral("beta"), QStringLiteral("1.0.0")),
                                      listed(QStringLiteral("gamma"), QStringLiteral("2.0.0"))});
        QCOMPARE(changed.count(), 1);
        // The same list again changes nothing.
        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("1.0.0")),
                                      listed(QStringLiteral("beta"), QStringLiteral("1.0.0")),
                                      listed(QStringLiteral("gamma"), QStringLiteral("2.0.0"))});
        QCOMPARE(changed.count(), 1);

        std::vector<PluginLibrary::WorkspaceUse> uses = library->workspaceUses();
        QCOMPARE(uses.size(), size_t(3));
        QCOMPARE(uses.at(0).entry.id, QStringLiteral("alpha"));
        QCOMPARE(uses.at(0).state, PluginLibrary::UseState::Installed);
        QCOMPARE(uses.at(1).entry.id, QStringLiteral("beta"));
        QCOMPARE(uses.at(1).state, PluginLibrary::UseState::NotInstalled);
        // A debugging folder counts as installed, and here it is older.
        QCOMPARE(uses.at(2).entry.id, QStringLiteral("gamma"));
        QCOMPARE(uses.at(2).state, PluginLibrary::UseState::Older);

        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("1.1.0"))});
        QCOMPARE(library->workspaceUses().front().state, PluginLibrary::UseState::Older);
        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("0.9.0"))});
        QCOMPARE(library->workspaceUses().front().state, PluginLibrary::UseState::Installed);
        // A version that does not parse counts as installed.
        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("new"))});
        QCOMPARE(library->workspaceUses().front().state, PluginLibrary::UseState::Installed);

        library->setEnabled(false);
        QVERIFY(library->workspaceUses().empty());
    }

    void newerInWorkspace()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));

        library->setWorkspacePlugins({listed(QStringLiteral("alpha"), QStringLiteral("1.1.0")),
                                      listed(QStringLiteral("beta"), QStringLiteral("1.0.0"))});
        const std::optional<PluginVersion> newer = library->newerInWorkspace(QStringLiteral("alpha"));
        QVERIFY(newer);
        QCOMPARE(newer->toString(), QStringLiteral("1.1.0"));
        QVERIFY(!library->newerInWorkspace(QStringLiteral("beta")));

        for (const QString &version : {QStringLiteral("1.0.0"), QStringLiteral("0.9.0"), QStringLiteral("bad")}) {
            library->setWorkspacePlugins({listed(QStringLiteral("alpha"), version)});
            QVERIFY(!library->newerInWorkspace(QStringLiteral("alpha")));
        }
    }

    void noteUsedEmitsUsed()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        QSignalSpy used(library.get(), &PluginLibrary::used);
        library->noteUsed(QStringLiteral("alpha"));
        QCOMPARE(used.count(), 1);
        QCOMPARE(used.at(0).at(0).toString(), QStringLiteral("alpha"));
        QCOMPARE(used.at(0).at(1).value<PluginSnapshotPtr>(), library->find(QStringLiteral("alpha"))->snapshot);

        library->noteUsed(QStringLiteral("missing"));
        QCOMPARE(used.count(), 1);
        library->setEnabled(false);
        library->noteUsed(QStringLiteral("alpha"));
        QCOMPARE(used.count(), 1);
    }

    void changedOnlyWhenSomethingDiffers()
    {
        QVERIFY(enableAndWait());
        QVERIFY(install(packed(QStringLiteral("alpha"), QStringLiteral("1.0.0"))));
        QSignalSpy changed(library.get(), &PluginLibrary::changed);
        library->setKnownWorkspaces({dir->filePath(QStringLiteral("elsewhere"))});
        library->setKnownWorkspaces({});
        library->setEnabled(true);
        library->snapshotForLoad(QStringLiteral("alpha"));
        library->removeDebugFolder(dir->filePath(QStringLiteral("never-added")));
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestPluginLibrary)
#include "tst_plugin_library.moc"
