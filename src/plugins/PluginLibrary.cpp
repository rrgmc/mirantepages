#include "plugins/PluginLibrary.h"

#include "core/DeviceSettings.h"
#include "platform/base/FileNames.h"
#include "platform/base/RealPath.h"
#include "plugins/PluginArchive.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginManifest.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QSaveFile>
#include <QSet>
#include <QThreadPool>

#include <algorithm>
#include <map>

namespace mirantepages {

namespace {

const QString kSuffix = QStringLiteral(".mpplugin");

// At most two archives unpacked at once: each can take 100 MB.
constexpr int kReadThreads = 2;

QString tr(const char *text) { return QCoreApplication::translate("Plugins", text); }

PluginSnapshotPtr refusedFile(const QString &path, const QString &error)
{
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->source = PluginSnapshot::Source::Installed;
    snapshot->path = path;
    snapshot->error = error;
    return snapshot;
}

// Reads a plugin file, refusing it from its size before reading it.
PluginSnapshotPtr readFile(const QString &path, const PluginVersion &appVersion)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return refusedFile(path, tr("Could not read %1: %2").arg(QDir::toNativeSeparators(path), file.errorString()));
    if (file.size() > plugins::kMaxArchiveBytes)
        return refusedFile(path, tr("The plugin file is larger than 20 MB."));
    // One byte more than the limit, in case the file grew since its size was
    // read.
    const QByteArray bytes = file.read(plugins::kMaxArchiveBytes + 1);
    if (bytes.size() > plugins::kMaxArchiveBytes)
        return refusedFile(path, tr("The plugin file is larger than 20 MB."));
    return plugins::readArchive(bytes, path, appVersion);
}

// Only the app writes plugins.d, always as <id>.mpplugin: another name means
// some other program put the file there.
PluginSnapshotPtr checkInstalledName(const PluginSnapshotPtr &snapshot)
{
    if (!snapshot->error.isEmpty())
        return snapshot;
    const QString expected = snapshot->manifest.id + kSuffix;
    if (QFileInfo(snapshot->path).fileName() == expected)
        return snapshot;
    auto copy = std::make_shared<PluginSnapshot>(*snapshot);
    copy->error = tr("The file name is not the plugin's id: it should be %1.").arg(expected);
    copy->files.clear();
    return copy;
}

// The id of an installed file: its manifest's, or its name when refused.
QString installedId(const PluginSnapshot &snapshot)
{
    if (snapshot.error.isEmpty())
        return snapshot.manifest.id;
    const QString name = QFileInfo(snapshot.path).fileName();
    return name.endsWith(kSuffix) ? name.chopped(kSuffix.size()) : name;
}

QString displayName(const PluginEntry &entry)
{
    if (entry.snapshot && entry.snapshot->error.isEmpty())
        return entry.snapshot->manifest.name;
    return entry.id;
}

// Compared field by field, so that a list read again from disk with the same
// entries changes nothing.
bool samePlugins(const std::vector<WorkspacePlugin> &a, const std::vector<WorkspacePlugin> &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const WorkspacePlugin &x, const WorkspacePlugin &y) {
        return x.id == y.id && x.name == y.name && x.version == y.version && x.updateUrl == y.updateUrl
               && x.extra == y.extra;
    });
}

bool sameEntry(const PluginEntry &a, const PluginEntry &b)
{
    return a.id == b.id && a.state == b.state && a.snapshot == b.snapshot && a.installed == b.installed
           && a.duplicates == b.duplicates;
}

// Whether path is base or inside it. Both canonical.
bool isInside(const QString &path, const QString &base)
{
    const Qt::CaseSensitivity cs = platform::fileNamesIgnoreCase() ? Qt::CaseInsensitive : Qt::CaseSensitive;
    if (path.compare(base, cs) == 0)
        return true;
    // A root such as "/" or "C:/" already ends in "/".
    const QString prefix = base.endsWith(u'/') ? base : base + u'/';
    return path.startsWith(prefix, cs);
}

} // namespace

QString pluginStateReason(const PluginEntry &entry)
{
    switch (entry.state) {
    case PluginState::Runs:
        return {};
    case PluginState::Refused:
        return entry.snapshot ? entry.snapshot->error : QString();
    case PluginState::Duplicate:
        return tr("Two debugging folders have this plugin's id.");
    case PluginState::InsideWorkspace:
        return tr("This plugin's debugging folder is inside a workspace folder.");
    }
    return {};
}

struct PluginLibrary::Private {
    Private(PluginLibrary *library, QString pluginsFolder, DeviceSettings &deviceSettings, PluginVersion version)
        : q(library), folder(std::move(pluginsFolder)), settings(deviceSettings), appVersion(std::move(version)),
          developerMode(deviceSettings.pluginDeveloperMode())
    {
        pool.setMaxThreadCount(kReadThreads);
    }

    PluginLibrary *q;
    QString folder;
    DeviceSettings &settings;
    PluginVersion appVersion;
    bool enabled = false;
    // Off: the debugging folders stay in the settings, unread (decision
    // 0079).
    bool developerMode = false;

    QThreadPool pool;
    // Results of reads started before the last setEnabled() are dropped.
    quint64 generation = 0;
    int pending = 0;   // reads of this generation not arrived yet

    std::map<QString, PluginSnapshotPtr> installed;   // by file path
    // Installed or uninstalled while reading: a read that arrives later is
    // older than what is there.
    QSet<QString> settled;
    std::map<QString, PluginSnapshotPtr> debugging;   // by folder, as in the settings
    std::map<QString, PluginSnapshotPtr> served;      // by id: what snapshotForLoad() gave out
    QStringList knownWorkspaces;
    std::vector<WorkspacePlugin> workspacePlugins;

    // What refresh() last published.
    std::vector<PluginEntry> entries;
    bool shownEnabled = false;
    bool shownReading = false;
    bool shownDeveloperMode = false;

    QString installedPath(const QString &id) const { return QDir(folder).absoluteFilePath(id + kSuffix); }

    bool reading() const { return enabled && pending > 0; }

    // Both sides with every link followed, a Windows junction too, so no
    // link reaches into a workspace.
    bool insideWorkspace(const QString &dir) const
    {
        const QString canonical = platform::realPath(dir);
        if (canonical.isEmpty())
            return false;
        for (const QString &workspace : knownWorkspaces) {
            const QString base = platform::realPath(workspace);
            if (!base.isEmpty() && isInside(canonical, base))
                return true;
        }
        return false;
    }

    // A running or would-be entry before a refused one of the same id.
    const PluginEntry *find(const QString &id) const
    {
        const PluginEntry *refused = nullptr;
        for (const PluginEntry &entry : entries) {
            if (entry.id != id)
                continue;
            if (entry.state != PluginState::Refused)
                return &entry;
            if (!refused)
                refused = &entry;
        }
        return refused;
    }

    const PluginEntry *running(const QString &id) const
    {
        const PluginEntry *entry = find(id);
        return entry && entry->state == PluginState::Runs ? entry : nullptr;
    }

    // The valid installed snapshot of id, if any.
    PluginSnapshotPtr installedSnapshot(const QString &id) const
    {
        const auto it = installed.find(installedPath(id));
        if (it != installed.end() && it->second->error.isEmpty() && it->second->manifest.id == id)
            return it->second;
        return nullptr;
    }

    std::vector<PluginEntry> computeEntries() const
    {
        std::vector<PluginEntry> result;
        if (!enabled)
            return result;

        std::map<QString, QList<PluginSnapshotPtr>> debuggingById;
        std::vector<PluginSnapshotPtr> refusedDebugging;
        for (const auto &[dir, snapshot] : debugging) {
            if (snapshot->error.isEmpty())
                debuggingById[snapshot->manifest.id].append(snapshot);
            else
                refusedDebugging.push_back(snapshot);
        }
        std::map<QString, PluginSnapshotPtr> installedById;
        std::vector<PluginSnapshotPtr> refusedInstalled;
        for (const auto &[path, snapshot] : installed) {
            if (snapshot->error.isEmpty())
                installedById[snapshot->manifest.id] = snapshot;
            else
                refusedInstalled.push_back(snapshot);
        }

        // A debugging folder replaces an installed plugin of its id.
        for (const auto &[id, folders] : debuggingById) {
            PluginEntry entry;
            entry.id = id;
            entry.snapshot = folders.first();
            if (const auto it = installedById.find(id); it != installedById.end()) {
                entry.installed = it->second;
                installedById.erase(it);
            }
            if (folders.size() > 1) {
                entry.state = PluginState::Duplicate;
                entry.duplicates = folders;
            } else {
                entry.state = insideWorkspace(entry.snapshot->path) ? PluginState::InsideWorkspace : PluginState::Runs;
            }
            result.push_back(std::move(entry));
        }
        for (const auto &[id, snapshot] : installedById)
            result.push_back(PluginEntry{id, PluginState::Runs, snapshot, snapshot, {}});

        // A refused file joins a debugging folder of its id, so it still has
        // a row to uninstall it from.
        for (const PluginSnapshotPtr &snapshot : refusedInstalled) {
            const QString id = installedId(*snapshot);
            const auto same = std::find_if(result.begin(), result.end(), [&](const PluginEntry &entry) {
                return entry.id == id && !entry.installed;
            });
            if (same != result.end())
                same->installed = snapshot;
            else
                result.push_back(PluginEntry{id, PluginState::Refused, snapshot, snapshot, {}});
        }
        for (const PluginSnapshotPtr &snapshot : refusedDebugging)
            result.push_back(PluginEntry{QFileInfo(snapshot->path).fileName(), PluginState::Refused, snapshot, {}, {}});

        std::stable_sort(result.begin(), result.end(), [](const PluginEntry &a, const PluginEntry &b) {
            if (const int c = QString::compare(displayName(a), displayName(b), Qt::CaseInsensitive); c != 0)
                return c < 0;
            return a.id < b.id;
        });
        return result;
    }

    // Publishes the entries, and emits changed() when anything differs.
    void refresh()
    {
        std::vector<PluginEntry> next = computeEntries();
        const bool differs =
            enabled != shownEnabled || reading() != shownReading || developerMode != shownDeveloperMode
            || next.size() != entries.size()
            || !std::equal(next.begin(), next.end(), entries.begin(), entries.end(), sameEntry);
        entries = std::move(next);
        shownEnabled = enabled;
        shownReading = reading();
        shownDeveloperMode = developerMode;
        for (auto it = served.begin(); it != served.end();) {
            if (running(it->first))
                ++it;
            else
                it = served.erase(it);
        }
        if (differs)
            emit q->changed();
    }

    void startReading()
    {
        const QFileInfoList files = QDir(folder).entryInfoList(
            {QStringLiteral("*") + kSuffix}, QDir::Files | QDir::Hidden | QDir::NoSymLinks | QDir::CaseSensitive,
            QDir::Name);
        for (const QFileInfo &info : files) {
            const QString path = QDir(folder).absoluteFilePath(info.fileName());
            if (info.size() > plugins::kMaxArchiveBytes) {
                installed[path] = refusedFile(path, tr("The plugin file is larger than 20 MB."));
                continue;
            }
            ++pending;
            // The worker captures only values; the library outlives it, as
            // its destructor waits for the pool.
            PluginLibrary *library = q;
            const quint64 started = generation;
            const PluginVersion version = appVersion;
            pool.start([library, started, path, version] {
                const PluginSnapshotPtr snapshot = checkInstalledName(readFile(path, version));
                QMetaObject::invokeMethod(
                    library, [library, started, snapshot] { library->d->arrived(started, snapshot); },
                    Qt::QueuedConnection);
            });
        }
    }

    void arrived(quint64 started, const PluginSnapshotPtr &snapshot)
    {
        if (started != generation || !enabled)
            return;
        --pending;
        if (!settled.contains(snapshot->path))
            installed[snapshot->path] = snapshot;
        if (pending == 0)
            refresh();
    }

    void readDebugFolders()
    {
        if (!developerMode)
            return;
        for (const QString &dir : settings.debugPluginFolders())
            debugging[dir] = plugins::readFolder(dir, appVersion);
    }
};

PluginLibrary::PluginLibrary(QString folder, DeviceSettings &settings, PluginVersion appVersion, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(this, std::move(folder), settings, std::move(appVersion)))
{
}

PluginLibrary::~PluginLibrary() { d->pool.waitForDone(); }

void PluginLibrary::setEnabled(bool on)
{
    if (on == d->enabled)
        return;
    d->enabled = on;
    ++d->generation;
    d->pending = 0;
    d->installed.clear();
    d->settled.clear();
    d->debugging.clear();
    d->served.clear();
    if (on) {
        d->startReading();
        d->readDebugFolders();
    }
    d->refresh();
}

bool PluginLibrary::isEnabled() const { return d->enabled; }

void PluginLibrary::setDeveloperMode(bool on)
{
    if (on == d->developerMode)
        return;
    d->settings.setPluginDeveloperMode(on);
    d->developerMode = on;
    d->debugging.clear();
    if (d->enabled)
        d->readDebugFolders();
    d->refresh();
}

bool PluginLibrary::isDeveloperMode() const { return d->developerMode; }

std::vector<PluginEntry> PluginLibrary::all() const { return d->entries; }

std::optional<PluginEntry> PluginLibrary::find(const QString &id) const
{
    if (const PluginEntry *entry = d->find(id))
        return *entry;
    return std::nullopt;
}

PluginSnapshotPtr PluginLibrary::snapshotForLoad(const QString &id)
{
    if (!d->enabled)
        return nullptr;
    // The folders of id, and refused ones, which may hold id once fixed.
    for (auto &[dir, snapshot] : d->debugging) {
        if (snapshot->error.isEmpty() && snapshot->manifest.id != id)
            continue;
        PluginSnapshotPtr fresh = plugins::readFolder(dir, d->appVersion);
        if (fresh->error != snapshot->error || fresh->files != snapshot->files)
            snapshot = std::move(fresh);
    }
    // Also checks the folders against the workspaces again.
    d->refresh();

    const PluginEntry *entry = d->running(id);
    if (!entry)
        return nullptr;
    d->served[id] = entry->snapshot;
    return entry->snapshot;
}

PluginSnapshotPtr PluginLibrary::served(const QString &id) const
{
    const PluginEntry *entry = d->running(id);
    if (!entry)
        return nullptr;
    const auto it = d->served.find(id);
    return it != d->served.end() ? it->second : entry->snapshot;
}

bool PluginLibrary::isReading() const { return d->reading(); }

InstallCheck PluginLibrary::check(const QString &file) const
{
    InstallCheck result;
    result.snapshot = readFile(file, d->appVersion);
    if (!result.snapshot->error.isEmpty()) {
        result.error = result.snapshot->error;
        return result;
    }

    const QString id = result.snapshot->manifest.id;
    PluginSnapshotPtr current = d->installedSnapshot(id);
    // Not read yet, as while the library still reads at start, or is off.
    if (!current && QFileInfo::exists(d->installedPath(id))) {
        current = checkInstalledName(readFile(d->installedPath(id), d->appVersion));
        if (!current->error.isEmpty())
            current = nullptr;
    }
    if (!current)
        return result;

    const PluginVersion &installedVersion = current->manifest.version;
    const PluginVersion &newVersion = result.snapshot->manifest.version;
    result.installedVersion = installedVersion;
    if (newVersion > installedVersion)
        result.action = InstallCheck::Action::Update;
    else if (newVersion == installedVersion)
        result.action = InstallCheck::Action::Reinstall;
    else
        result.action = InstallCheck::Action::Downgrade;
    return result;
}

QString PluginLibrary::install(const InstallCheck &checked)
{
    if (!d->enabled)
        return tr("Plugins are turned off.");
    if (!checked.error.isEmpty())
        return checked.error;
    if (!checked.snapshot || !checked.snapshot->error.isEmpty())
        return tr("This file cannot be installed.");

    const QString id = checked.snapshot->manifest.id;
    if (!QDir().mkpath(d->folder))
        return tr("Could not make the folder %1.").arg(QDir::toNativeSeparators(d->folder));
    const QString path = d->installedPath(id);
    QSaveFile out(path);
    const QByteArray &bytes = checked.snapshot->bytes;
    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
        return tr("Could not write %1: %2").arg(QDir::toNativeSeparators(path), out.errorString());

    // The bytes written are the bytes checked, so the checked snapshot is
    // the installed one, at its new path.
    auto snapshot = std::make_shared<PluginSnapshot>(*checked.snapshot);
    snapshot->source = PluginSnapshot::Source::Installed;
    snapshot->path = path;
    d->installed[path] = snapshot;
    d->settled.insert(path);
    d->refresh();

    // A copy: a slot of changed() or used() may refresh the entries.
    const PluginEntry *entry = d->running(id);
    const PluginSnapshotPtr running = entry ? entry->snapshot : PluginSnapshotPtr(snapshot);
    emit used(id, running);
    return {};
}

QString PluginLibrary::uninstall(const QString &id)
{
    if (!d->enabled)
        return tr("Plugins are turned off.");

    // Only a file the library knows, or one named for a valid id, so an id
    // never becomes a path of its own.
    QString path;
    for (const auto &[file, snapshot] : d->installed) {
        if (installedId(*snapshot) == id) {
            path = file;
            break;
        }
    }
    if (path.isEmpty() && isPluginId(id) && QFileInfo::exists(d->installedPath(id)))
        path = d->installedPath(id);
    if (path.isEmpty())
        return tr("%1 is not installed.").arg(id);

    if (QFileInfo::exists(path) && !QFile::remove(path))
        return tr("Could not remove %1.").arg(QDir::toNativeSeparators(path));
    d->installed.erase(path);
    d->settled.insert(path);
    d->refresh();
    return {};
}

QStringList PluginLibrary::debugFolders() const { return d->settings.debugPluginFolders(); }

QString PluginLibrary::addDebugFolder(const QString &dir)
{
    const QFileInfo info(dir);
    // A Windows shortcut is a file that only Explorer follows: its folder
    // could not be checked against the workspaces the same way each time.
    if (info.isShortcut())
        return tr("%1 is a shortcut. Add the folder itself.").arg(QDir::toNativeSeparators(dir));
    if (!d->developerMode)
        return tr("Debugging folders need plugin developer mode, in Settings.");
    if (dir.isEmpty() || !info.isDir())
        return tr("The folder %1 does not exist.").arg(QDir::toNativeSeparators(dir));
    const QString path = QDir::cleanPath(info.absoluteFilePath());
    if (d->insideWorkspace(path))
        return tr("The folder %1 is inside a workspace folder. A debugging folder must be outside every "
                  "workspace, so that sync cannot change the code that runs.")
            .arg(QDir::toNativeSeparators(path));

    QStringList dirs = d->settings.debugPluginFolders();
    const QString canonical = platform::realPath(path);
    const Qt::CaseSensitivity cs = platform::fileNamesIgnoreCase() ? Qt::CaseInsensitive : Qt::CaseSensitive;
    for (const QString &existing : dirs) {
        if (existing.compare(path, cs) == 0 || platform::realPath(existing).compare(canonical, cs) == 0)
            return tr("The folder %1 is already a debugging folder.").arg(QDir::toNativeSeparators(path));
    }
    dirs.append(path);
    d->settings.setDebugPluginFolders(dirs);

    if (d->enabled) {
        d->debugging[path] = plugins::readFolder(path, d->appVersion);
        d->refresh();
    }
    return {};
}

void PluginLibrary::removeDebugFolder(const QString &dir)
{
    QStringList dirs = d->settings.debugPluginFolders();
    if (!dirs.removeAll(dir))
        return;
    d->settings.setDebugPluginFolders(dirs);
    d->debugging.erase(dir);
    d->refresh();
}

void PluginLibrary::setKnownWorkspaces(const QStringList &dirs)
{
    d->knownWorkspaces = dirs;
    d->refresh();
}

void PluginLibrary::setWorkspacePlugins(const std::vector<WorkspacePlugin> &plugins)
{
    if (samePlugins(plugins, d->workspacePlugins))
        return;
    d->workspacePlugins = plugins;
    if (d->enabled)
        emit changed();
}

std::vector<PluginLibrary::WorkspaceUse> PluginLibrary::workspaceUses() const
{
    std::vector<WorkspaceUse> uses;
    if (!d->enabled)
        return uses;
    for (const WorkspacePlugin &plugin : d->workspacePlugins) {
        WorkspaceUse use{plugin, UseState::NotInstalled};
        // A debugging folder counts as installed, whether it runs or not.
        PluginSnapshotPtr here;
        if (const PluginEntry *entry = d->find(plugin.id)) {
            if (entry->snapshot && entry->snapshot->error.isEmpty())
                here = entry->snapshot;
            else if (entry->installed && entry->installed->error.isEmpty())
                here = entry->installed;
        }
        if (here) {
            // A version that does not parse counts as installed.
            const std::optional<PluginVersion> listed = PluginVersion::parse(plugin.version);
            use.state = listed && *listed > here->manifest.version ? UseState::Older : UseState::Installed;
        }
        uses.push_back(std::move(use));
    }
    return uses;
}

std::optional<PluginVersion> PluginLibrary::newerInWorkspace(const QString &id) const
{
    const PluginEntry *entry = d->running(id);
    if (!entry)
        return std::nullopt;
    for (const WorkspacePlugin &plugin : d->workspacePlugins) {
        if (plugin.id != id)
            continue;
        const std::optional<PluginVersion> listed = PluginVersion::parse(plugin.version);
        if (listed && *listed > entry->snapshot->manifest.version)
            return listed;
        return std::nullopt;
    }
    return std::nullopt;
}

void PluginLibrary::noteUsed(const QString &id)
{
    if (const PluginEntry *entry = d->running(id)) {
        const PluginSnapshotPtr running = entry->snapshot;   // a slot may refresh the entries
        emit used(id, running);
    }
}

PluginVersion PluginLibrary::appVersion() const { return d->appVersion; }

} // namespace mirantepages
