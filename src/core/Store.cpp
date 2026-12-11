// Adapted from mirante-core src/core/Store.cpp.
#include "core/Store.h"

#include "core/ConflictNames.h"
#include "core/Edits.h"
#include "core/FileWriter.h"
#include "core/FolderWatcher.h"
#include "core/Migrations.h"
#include "core/Model.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace mirantepages {

using migrations::FileKind;

namespace {

const QString kSchemaVersion = QStringLiteral("schemaVersion");

const QString kGroups = QStringLiteral("groups");
const QString kProjects = QStringLiteral("projects");
const QString kTasks = QStringLiteral("tasks");
const QString kInbox = QStringLiteral("inbox");
const QString kFocus = QStringLiteral("focus");
const QString kWorkspaceFile = QStringLiteral("workspace.mirantepages");
const QString kJson = QStringLiteral(".json");

// A write can fail for a moment while another program, such as a virus
// scanner or a sync tool, holds the file open. Flushing tries again a few
// times, and a write that still fails is tried again every kRetryInterval.
constexpr int kFlushAttempts = 5;
constexpr int kFlushPause = 100;      // ms
constexpr int kRetryInterval = 5000;  // ms
constexpr int kDefaultReloadDelay = 300;
constexpr int kDefaultWriteDelay = 500;

// The subfolders of a workspace, each with one kind of entity file.
struct Subfolder
{
    QString name;
    FileKind kind;
};

const std::array<Subfolder, 5> &subfolders()
{
    static const std::array<Subfolder, 5> all = {{
        {kGroups, FileKind::Group},
        {kProjects, FileKind::Project},
        {kTasks, FileKind::Task},
        {kInbox, FileKind::InboxEntry},
        {kFocus, FileKind::FocusGroup},
    }};
    return all;
}

QString pathOf(const QString &subfolder, const QString &id)
{
    return subfolder + QLatin1Char('/') + id + kJson;
}

QString filePath(const QString &dir, const QString &relPath)
{
    return dir + QLatin1Char('/') + relPath;
}

// What a path relative to the workspace folder names: an entity file or
// workspace.mirantepages.
struct FileRef
{
    FileKind kind = FileKind::Workspace;
    QString id;   // empty for workspace.mirantepages
};

std::optional<FileRef> refOf(const QString &relPath)
{
    if (relPath == kWorkspaceFile)
        return FileRef{FileKind::Workspace, {}};
    const int slash = int(relPath.indexOf(QLatin1Char('/')));
    if (slash < 0 || !relPath.endsWith(kJson))
        return std::nullopt;
    const QString subfolder = relPath.left(slash);
    const QString id = relPath.mid(slash + 1).chopped(kJson.size());
    if (id.isEmpty() || id.contains(QLatin1Char('/')))
        return std::nullopt;
    for (const Subfolder &known : subfolders()) {
        if (known.name == subfolder)
            return FileRef{known.kind, id};
    }
    return std::nullopt;
}

// The temporary file of QSaveFile: the real name followed by a dot and six
// random letters or digits, such as "<uuid>.json.AbCdEf".
const QRegularExpression &saveFileTemporary()
{
    static const QRegularExpression re(QStringLiteral("\\.[0-9A-Za-z]+\\.[0-9A-Za-z]{6}$"));
    return re;
}

// Files that belong to the system, a sync tool or an editor rather than to
// the workspace: hidden files, lock files and files still being written.
bool ignoredName(const QString &name)
{
    if (name.startsWith(QLatin1Char('.')) || name.startsWith(QLatin1Char('~')))
        return true;
    static const std::array<QLatin1String, 5> suffixes = {
        QLatin1String(".tmp"), QLatin1String(".temp"), QLatin1String(".partial"),
        QLatin1String(".part"), QLatin1String(".crdownload"),
    };
    for (const QLatin1String &suffix : suffixes) {
        if (name.endsWith(suffix, Qt::CaseInsensitive))
            return true;
    }
    return saveFileTemporary().match(name).hasMatch();
}

// The names of the files in a folder, sorted, without the ignored ones. A
// missing folder has none.
QStringList fileNames(const QString &folderPath)
{
    const QDir folder(folderPath);
    if (!folder.exists())
        return {};
    QStringList names;
    const QStringList all = folder.entryList(QDir::Files, QDir::Name);
    for (const QString &name : all) {
        if (!ignoredName(name))
            names << name;
    }
    return names;
}

// Whether name is an entity file of a subfolder: "*.json" and not a conflict copy.
bool entityFileName(const QString &name)
{
    return name.endsWith(kJson, Qt::CaseInsensitive) && conflicts::originalOf(name).isEmpty();
}

// Parses and migrates the content of one file. Returns the content without
// schemaVersion, or nullopt and a message. *newer tells whether the file was
// written by a newer version of the app.
std::optional<QJsonObject> parseFile(const QByteArray &bytes, FileKind kind, QString *message,
                                     bool *newer = nullptr)
{
    if (newer)
        *newer = false;
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError) {
        *message = QCoreApplication::translate("Store", "not valid JSON: %1").arg(error.errorString());
        return std::nullopt;
    }
    if (!document.isObject()) {
        *message = QCoreApplication::translate("Store", "not a JSON object");
        return std::nullopt;
    }
    QJsonObject json = document.object();
    const QJsonValue version = json.value(kSchemaVersion);
    if (newer)
        *newer = version.isDouble() && version.toDouble() > migrations::currentSchemaVersion;
    if (!migrations::migrate(kind, json, message))
        return std::nullopt;
    json.remove(kSchemaVersion);
    return json;
}

// Converts the content of a file with T::fromJson. The entity's id must match
// the file name.
template <typename T>
std::optional<T> entityOf(const QJsonObject &json, const QString &id, QString *message)
{
    std::optional<T> entity = T::fromJson(json, message);
    if (!entity)
        return std::nullopt;
    if (entity->id != id) {
        *message = QCoreApplication::translate("Store", "the file name does not match the id \"%1\"")
                       .arg(entity->id);
        return std::nullopt;
    }
    return entity;
}

QString cannotBeRead(const QString &error)
{
    return QCoreApplication::translate("Store", "cannot be read: %1").arg(error);
}

QString groupNotFound(const QString &group)
{
    return QCoreApplication::translate("Store", "group \"%1\" not found").arg(group);
}

QString projectNotFound(const QString &project)
{
    return QCoreApplication::translate("Store", "project \"%1\" not found").arg(project);
}

// What loading a folder found, beyond the entities it puts in the model.
struct Loaded
{
    std::vector<LoadProblem> problems;
    // Files that could not be read or used: they are never written over.
    QSet<QString> unreadable;
    // Files of a newer schema version: they are never written over either.
    QSet<QString> newer;
    // Files left out because their parent is missing: tried again after
    // every reload.
    QSet<QString> orphans;

    void unusable(const QString &path, const QString &message, bool isNewer)
    {
        problems.push_back({path, message});
        unreadable.insert(path);
        if (isNewer)
            newer.insert(path);
    }
};

// One file of a subfolder: its path relative to the workspace folder, its id
// as given by the file name, and its content without schemaVersion.
struct EntityFile
{
    QString path;
    QString id;
    QJsonObject json;
};

// Reads every entity file of one subfolder.
std::vector<EntityFile> readFolder(const QString &dir, const Subfolder &subfolder, Loaded *loaded)
{
    std::vector<EntityFile> files;
    const QString folderPath = filePath(dir, subfolder.name);
    for (const QString &name : fileNames(folderPath)) {
        if (!entityFileName(name))
            continue;
        const QString path = subfolder.name + QLatin1Char('/') + name;
        QFile file(folderPath + QLatin1Char('/') + name);
        if (!file.open(QIODevice::ReadOnly)) {
            loaded->unusable(path, cannotBeRead(file.errorString()), false);
            continue;
        }
        QString message;
        bool newer = false;
        std::optional<QJsonObject> json = parseFile(file.readAll(), subfolder.kind, &message, &newer);
        if (!json) {
            loaded->unusable(path, message, newer);
            continue;
        }
        files.push_back({path, name.chopped(kJson.size()), std::move(*json)});
    }
    return files;
}

template <typename T>
std::vector<T> parse(const std::vector<EntityFile> &files, Loaded *loaded)
{
    std::vector<T> entities;
    for (const EntityFile &file : files) {
        QString message;
        std::optional<T> entity = entityOf<T>(file.json, file.id, &message);
        if (!entity) {
            loaded->unusable(file.path, message, false);
            continue;
        }
        entities.push_back(std::move(*entity));
    }
    return entities;
}

template <typename T>
QSet<QString> idsOf(const std::vector<T> &entities)
{
    QSet<QString> ids;
    for (const T &entity : entities)
        ids.insert(entity.id);
    return ids;
}

// Keeps the entities whose parent is in kept, reporting the others with
// message(parent id).
template <typename T, typename ParentId, typename Message>
std::vector<T> withParent(std::vector<T> entities, const QSet<QString> &kept, ParentId parentId,
                          const QString &subfolder, Message message, Loaded *loaded)
{
    std::vector<T> result;
    for (T &entity : entities) {
        const QString parent = parentId(entity);
        if (kept.contains(parent)) {
            result.push_back(std::move(entity));
        } else {
            const QString path = pathOf(subfolder, entity.id);
            loaded->problems.push_back({path, message(parent)});
            loaded->orphans.insert(path);
        }
    }
    return result;
}

// Reads workspace.mirantepages. A missing file is not a problem here: open()
// checks for it.
std::optional<WorkspaceInfo> readWorkspaceFile(const QString &dir, Loaded *loaded)
{
    QFile file(filePath(dir, kWorkspaceFile));
    if (!file.exists())
        return std::nullopt;
    if (!file.open(QIODevice::ReadOnly)) {
        loaded->unusable(kWorkspaceFile, cannotBeRead(file.errorString()), false);
        return std::nullopt;
    }
    QString message;
    bool newer = false;
    const std::optional<QJsonObject> json = parseFile(file.readAll(), FileKind::Workspace, &message, &newer);
    if (!json) {
        loaded->unusable(kWorkspaceFile, message, newer);
        return std::nullopt;
    }
    std::optional<WorkspaceInfo> info = WorkspaceInfo::fromJson(*json, &message);
    if (!info)
        loaded->unusable(kWorkspaceFile, message, false);
    return info;
}

QJsonObject withSchemaVersion(QJsonObject json)
{
    json.insert(kSchemaVersion, migrations::currentSchemaVersion);
    return json;
}

// Whether the file at path has a schemaVersion above the current one.
bool isNewer(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonValue version = QJsonDocument::fromJson(file.readAll()).object().value(kSchemaVersion);
    return version.isDouble() && version.toDouble() > migrations::currentSchemaVersion;
}

void sortProblems(std::vector<LoadProblem> &problems)
{
    std::sort(problems.begin(), problems.end(), [](const LoadProblem &a, const LoadProblem &b) {
        return a.file < b.file || (a.file == b.file && a.message < b.message);
    });
}

// Reads dir into model with one reset().
Loaded loadFolder(const QString &dir, Model &model)
{
    Loaded loaded;
    const auto &folders = subfolders();

    std::optional<WorkspaceInfo> workspace = readWorkspaceFile(dir, &loaded);
    std::vector<Group> groups = parse<Group>(readFolder(dir, folders[0], &loaded), &loaded);
    std::vector<Project> projects = parse<Project>(readFolder(dir, folders[1], &loaded), &loaded);
    std::vector<Task> tasks = parse<Task>(readFolder(dir, folders[2], &loaded), &loaded);
    std::vector<InboxEntry> inbox = parse<InboxEntry>(readFolder(dir, folders[3], &loaded), &loaded);
    // A focus tab group needs no parent: the ids it names may match no item.
    std::vector<FocusGroup> focusGroups = parse<FocusGroup>(readFolder(dir, folders[4], &loaded), &loaded);

    // A project whose group is missing is left out, and so is a task whose
    // project is missing or was left out.
    QSet<QString> leftOutProjects = idsOf(projects);
    projects = withParent(
        std::move(projects), idsOf(groups), [](const Project &p) { return p.groupId; }, kProjects,
        groupNotFound, &loaded);
    leftOutProjects.subtract(idsOf(projects));
    tasks = withParent(
        std::move(tasks), idsOf(projects), [](const Task &t) { return t.projectId; }, kTasks,
        [&leftOutProjects](const QString &project) {
            return leftOutProjects.contains(project)
                ? QCoreApplication::translate("Store", "project \"%1\" was left out").arg(project)
                : projectNotFound(project);
        },
        &loaded);

    sortProblems(loaded.problems);

    ModelData data;
    if (workspace)
        data.workspace = std::move(*workspace);
    data.groups = std::move(groups);
    data.projects = std::move(projects);
    data.tasks = std::move(tasks);
    data.inbox = std::move(inbox);
    data.focusGroups = std::move(focusGroups);
    model.reset(std::move(data));
    return loaded;
}

// The file a conflict copy is a copy of, both relative to the workspace folder.
QString originalPath(const QString &copy)
{
    const int slash = int(copy.lastIndexOf(QLatin1Char('/')));
    const QString original = conflicts::originalOf(copy.mid(slash + 1));
    if (original.isEmpty())
        return {};
    return slash < 0 ? original : copy.left(slash + 1) + original;
}

} // namespace

namespace store {

QString workspaceFileName() { return kWorkspaceFile; }

QString taskPath(const QString &taskId) { return pathOf(kTasks, taskId); }

QString inboxPath(const QString &entryId) { return pathOf(kInbox, entryId); }

QString focusPath(const QString &focusGroupId) { return pathOf(kFocus, focusGroupId); }

bool isIgnored(const QString &fileName) { return ignoredName(fileName); }

bool isEntityFile(const QString &fileName) { return entityFileName(fileName); }

std::optional<QJsonObject> fileFor(const Model &model, const QString &relPath)
{
    const std::optional<FileRef> ref = refOf(relPath);
    if (!ref)
        return std::nullopt;
    switch (ref->kind) {
    case FileKind::Workspace:
        // A workspace without an id was never read from a file.
        if (!model.workspace().id.isEmpty())
            return withSchemaVersion(model.workspace().toJson());
        break;
    case FileKind::Group:
        if (const Group *group = model.group(ref->id))
            return withSchemaVersion(group->toJson());
        break;
    case FileKind::Project:
        if (const Project *project = model.project(ref->id))
            return withSchemaVersion(project->toJson());
        break;
    case FileKind::Task:
        if (const Task *task = model.task(ref->id))
            return withSchemaVersion(task->toJson());
        break;
    case FileKind::InboxEntry:
        if (const InboxEntry *entry = model.inboxEntry(ref->id))
            return withSchemaVersion(entry->toJson());
        break;
    case FileKind::FocusGroup:
        if (const FocusGroup *group = model.focusGroup(ref->id))
            return withSchemaVersion(group->toJson());
        break;
    }
    return std::nullopt;
}

bool isWorkspace(const QString &dir)
{
    return !dir.isEmpty() && QFileInfo(filePath(dir, kWorkspaceFile)).isFile();
}

QStringList newerFiles(const QString &dir)
{
    QStringList found;
    if (isNewer(filePath(dir, kWorkspaceFile)))
        found << kWorkspaceFile;
    for (const Subfolder &subfolder : subfolders()) {
        const QString folderPath = filePath(dir, subfolder.name);
        for (const QString &name : fileNames(folderPath)) {
            if (entityFileName(name) && isNewer(folderPath + QLatin1Char('/') + name))
                found << subfolder.name + QLatin1Char('/') + name;
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

QStringList conflictCopies(const QString &dir)
{
    QStringList found;
    for (const QString &name : fileNames(dir)) {
        if (conflicts::originalOf(name) == kWorkspaceFile)
            found << name;
    }
    for (const Subfolder &subfolder : subfolders()) {
        for (const QString &name : fileNames(filePath(dir, subfolder.name))) {
            const QString original = conflicts::originalOf(name);
            if (original.endsWith(kJson, Qt::CaseInsensitive))
                found << subfolder.name + QLatin1Char('/') + name;
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

LoadResult load(const QString &dir, Model &model)
{
    Loaded loaded = loadFolder(dir, model);
    LoadResult result;
    result.opened = true;
    result.problems = std::move(loaded.problems);
    result.conflictCopies = conflictCopies(dir);
    return result;
}

std::map<QString, QJsonObject> serialise(const Model &model)
{
    // Walks the hierarchy from the groups. load() never keeps an entity whose
    // parent is missing, so this reaches every project and task.
    QStringList paths;
    for (const Group *group : model.groups()) {
        paths << pathOf(kGroups, group->id);
        for (const Project *project : model.projectsOfGroup(group->id)) {
            paths << pathOf(kProjects, project->id);
            for (const Task *task : model.tasksOfProject(project->id))
                paths << pathOf(kTasks, task->id);
        }
    }
    for (const InboxEntry *entry : model.inboxEntries())
        paths << pathOf(kInbox, entry->id);
    for (const FocusGroup *group : model.focusGroups())
        paths << pathOf(kFocus, group->id);
    paths << kWorkspaceFile;

    std::map<QString, QJsonObject> files;
    for (const QString &path : std::as_const(paths)) {
        if (std::optional<QJsonObject> json = fileFor(model, path))
            files.emplace(path, std::move(*json));
    }
    return files;
}

// QJsonObject keeps its keys sorted, so the output has sorted keys.
QByteArray toBytes(const QJsonObject &json) { return QJsonDocument(json).toJson(QJsonDocument::Indented); }

} // namespace store

// The Store. Writing: each model signal names one file, which is scheduled
// with the FileWriter. Reloading: each file the FolderWatcher reports is read,
// migrated and applied with the model's setters, while `applying` makes the
// signal handlers ignore the resulting signals, so a reload is never written
// back.
//
// Orphans: like load(), a reload skips a project or task whose parent is not
// in the model, and reports it. Such files are tried again after every
// reload, so a parent that arrives later brings them in. When an external
// removal of a group or project takes children with it (the model's removers
// cascade), the children whose files still exist are reported the same way.
//
// Files that are never written over: those of a newer schema version, and
// those that could not be read or used, at loading or at a reload. A change
// to their entity is refused, and their problem says so, until the file is
// read again successfully or removed.
//
// Changes made elsewhere win: a file the watcher reports changed or removed
// drops its pending local write, and the writer forgets what it last wrote
// there. A write that fails holds back the writes after it (FileWriter), so
// the files on disk never show half of a move.
struct Store::Private
{
    explicit Private(Model &model) : model(model) {}

    Store *q = nullptr;
    Model &model;
    QString dir;
    LoadResult lastResult;
    FileWriter *writer = nullptr;       // null when closed or read-only
    FolderWatcher *watcher = nullptr;   // likewise
    bool applying = false;              // a reload is being applied to the model
    QTimer retryTimer;                  // tries failed writes again
    int writeDelay = kDefaultWriteDelay;
    int reloadDelay = kDefaultReloadDelay;

    // Problems of files on disk, from loading and reloading, by path.
    std::map<QString, QString> fileProblems;
    // Writes that failed, by path.
    std::map<QString, QString> writeProblems;
    // Files with a problem whose entity changed here: the change was not saved.
    QSet<QString> refused;
    bool problemsDirty = false;

    QSet<QString> newer;        // files of a newer schemaVersion
    QSet<QString> unreadable;   // files that could not be read or used
    QSet<QString> orphans;      // files whose parent was missing
    QStringList conflictCopies;

    void setFileProblem(const QString &path, const QString &message);
    void clearFileProblem(const QString &path);
    void notifyProblems();

    bool keptAsIs(const QString &path) const { return newer.contains(path) || unreadable.contains(path); }
    void refuse(const QString &path);
    void entitySignal(const QString &subfolder, const QString &id);
    void workspaceSignal();

    enum class Reload { Applied, Problem, Orphan };
    Reload reloadFile(const QString &path);
    void reloadFiles(QStringList paths);
    void removeFiles(QStringList paths);
    void retryOrphans();
    // Paths changed or removed elsewhere: their pending local writes are
    // dropped, so the other change wins, and the writer forgets what it
    // last wrote there, so the same content written again elsewhere is
    // still reloaded. Their failed writes are no longer problems.
    void forgetLocalWrites(const QStringList &paths);
    // Whether the task file at path, as it is on disk, lacks a tab group or
    // an item that the model's task holds.
    bool dropsFromTask(const QString &path) const;

    void flushWriter();
    void onConflictCopies(const QStringList &copies);
    void stop(bool notify);
};

void Store::Private::setFileProblem(const QString &path, const QString &message)
{
    auto it = fileProblems.find(path);
    if (it != fileProblems.end() && it->second == message)
        return;
    fileProblems[path] = message;
    problemsDirty = true;
}

void Store::Private::clearFileProblem(const QString &path)
{
    if (fileProblems.erase(path) > 0)
        problemsDirty = true;
    if (refused.remove(path))
        problemsDirty = true;
}

void Store::Private::notifyProblems()
{
    if (!problemsDirty)
        return;
    problemsDirty = false;
    emit q->problemsChanged();
}

void Store::Private::refuse(const QString &path)
{
    if (refused.contains(path))
        return;
    refused.insert(path);
    problemsDirty = true;
    notifyProblems();
}

void Store::Private::entitySignal(const QString &subfolder, const QString &id)
{
    if (!writer || applying)
        return;
    const QString path = pathOf(subfolder, id);
    if (keptAsIs(path)) {
        refuse(path);
        return;
    }
    const std::optional<QJsonObject> json = store::fileFor(model, path);
    writer->schedule(path, json ? std::optional<QByteArray>(store::toBytes(*json)) : std::nullopt);
}

void Store::Private::workspaceSignal()
{
    if (!writer || applying)
        return;
    if (keptAsIs(kWorkspaceFile)) {
        refuse(kWorkspaceFile);
        return;
    }
    // workspace.mirantepages is never deleted: the folder would stop being a
    // workspace.
    if (const std::optional<QJsonObject> json = store::fileFor(model, kWorkspaceFile))
        writer->schedule(kWorkspaceFile, store::toBytes(*json));
}

Store::Private::Reload Store::Private::reloadFile(const QString &path)
{
    const std::optional<FileRef> ref = refOf(path);
    if (!ref)
        return Reload::Applied;   // names no entity file

    QFile file(filePath(dir, path));
    if (!file.exists())
        return Reload::Applied;   // its removal is reported apart

    // A file that cannot be used is reported, and the model keeps the
    // entity as it was.
    const auto unusable = [&](const QString &message, bool isNewer) {
        unreadable.insert(path);
        if (isNewer)
            newer.insert(path);
        else
            newer.remove(path);
        orphans.remove(path);
        setFileProblem(path, message);
        return Reload::Problem;
    };
    if (!file.open(QIODevice::ReadOnly))
        return unusable(cannotBeRead(file.errorString()), false);

    QString message;
    bool isNewer = false;
    const std::optional<QJsonObject> json = parseFile(file.readAll(), ref->kind, &message, &isNewer);
    if (!json)
        return unusable(message, isNewer);

    // Parsed and checked before anything changes in the model.
    std::optional<WorkspaceInfo> workspace;
    std::optional<Group> group;
    std::optional<Project> project;
    std::optional<Task> task;
    std::optional<InboxEntry> entry;
    std::optional<FocusGroup> focusGroup;
    bool parsed = false;
    switch (ref->kind) {
    case FileKind::Workspace:
        workspace = WorkspaceInfo::fromJson(*json, &message);
        parsed = workspace.has_value();
        break;
    case FileKind::Group:
        group = entityOf<Group>(*json, ref->id, &message);
        parsed = group.has_value();
        break;
    case FileKind::Project:
        project = entityOf<Project>(*json, ref->id, &message);
        parsed = project.has_value();
        break;
    case FileKind::Task:
        task = entityOf<Task>(*json, ref->id, &message);
        parsed = task.has_value();
        break;
    case FileKind::InboxEntry:
        entry = entityOf<InboxEntry>(*json, ref->id, &message);
        parsed = entry.has_value();
        break;
    case FileKind::FocusGroup:
        focusGroup = entityOf<FocusGroup>(*json, ref->id, &message);
        parsed = focusGroup.has_value();
        break;
    }
    if (!parsed)
        return unusable(message, false);

    newer.remove(path);
    unreadable.remove(path);

    Reload result = Reload::Applied;
    applying = true;
    // Files read from disk carry their own changed times.
    const bool stamping = model.stampsChanges();
    model.setStampChanges(false);
    if (workspace) {
        model.setWorkspace(*workspace);
    } else if (group) {
        model.setGroup(*group);
    } else if (project) {
        if (model.group(project->groupId)) {
            model.setProject(*project);
        } else {
            message = groupNotFound(project->groupId);
            result = Reload::Orphan;
        }
    } else if (task) {
        if (model.project(task->projectId)) {
            model.setTask(*task);
        } else {
            message = projectNotFound(task->projectId);
            result = Reload::Orphan;
        }
    } else if (entry) {
        model.setInboxEntry(*entry);
    } else if (focusGroup) {
        model.setFocusGroup(*focusGroup);
    }
    model.setStampChanges(stamping);
    applying = false;

    if (result == Reload::Orphan) {
        orphans.insert(path);
        setFileProblem(path, message);
    } else {
        orphans.remove(path);
        clearFileProblem(path);
    }
    return result;
}

namespace {

// The order in which files are applied: parents before children, and focus
// tab groups after the tasks and Inbox entries whose items they name.
int reloadRank(const QString &path)
{
    const std::optional<FileRef> ref = refOf(path);
    if (!ref)
        return 6;
    switch (ref->kind) {
    case FileKind::Workspace: return 0;
    case FileKind::Group: return 1;
    case FileKind::Project: return 2;
    case FileKind::Task: return 3;
    case FileKind::InboxEntry: return 4;
    case FileKind::FocusGroup: return 5;
    }
    return 6;
}

} // namespace

bool Store::Private::dropsFromTask(const QString &path) const
{
    const std::optional<FileRef> ref = refOf(path);
    if (!ref || ref->kind != FileKind::Task)
        return false;
    const Task *current = model.task(ref->id);
    if (!current)
        return false;
    QFile file(filePath(dir, path));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QString message;
    const std::optional<QJsonObject> json = parseFile(file.readAll(), ref->kind, &message);
    if (!json)
        return false;
    const std::optional<Task> task = entityOf<Task>(*json, ref->id, &message);
    if (!task)
        return false;

    QSet<QString> held;
    for (const TabGroup &tabGroup : task->tabGroups) {
        held.insert(tabGroup.id);
        for (const Item &item : tabGroup.items)
            held.insert(item.id);
    }
    for (const TabGroup &tabGroup : current->tabGroups) {
        if (!held.contains(tabGroup.id))
            return true;
        for (const Item &item : tabGroup.items) {
            if (!held.contains(item.id))
                return true;
        }
    }
    return false;
}

void Store::Private::reloadFiles(QStringList paths)
{
    // Parents before children. Among tasks, those that only gain or keep tab
    // groups and items come before those that drop some: a move made
    // elsewhere, whose two files arrive together, then never leaves a tab
    // group or an item in no task between the two.
    QSet<QString> dropping;
    for (const QString &path : std::as_const(paths)) {
        if (dropsFromTask(path))
            dropping.insert(path);
    }
    std::stable_sort(paths.begin(), paths.end(), [&dropping](const QString &a, const QString &b) {
        const int rankA = reloadRank(a);
        const int rankB = reloadRank(b);
        if (rankA != rankB)
            return rankA < rankB;
        return !dropping.contains(a) && dropping.contains(b);
    });
    for (const QString &path : std::as_const(paths))
        reloadFile(path);
    retryOrphans();
    notifyProblems();
}

void Store::Private::retryOrphans()
{
    bool progress = true;
    while (progress && !orphans.isEmpty()) {
        progress = false;
        QStringList paths = orphans.values();
        std::stable_sort(paths.begin(), paths.end(), [](const QString &a, const QString &b) {
            return reloadRank(a) < reloadRank(b) || (reloadRank(a) == reloadRank(b) && a < b);
        });
        for (const QString &path : std::as_const(paths)) {
            if (!QFileInfo::exists(filePath(dir, path))) {
                orphans.remove(path);
                clearFileProblem(path);
                continue;
            }
            if (reloadFile(path) == Reload::Applied)
                progress = true;
        }
    }
}

void Store::Private::removeFiles(QStringList paths)
{
    // Children first, so a cascade in the model takes only entities whose
    // files are still there.
    std::stable_sort(paths.begin(), paths.end(),
                     [](const QString &a, const QString &b) { return reloadRank(a) > reloadRank(b); });

    // The children a cascade removes, with the problem to report if their
    // file is still on disk.
    std::vector<std::pair<QString, QString>> cascaded;
    const auto collectTasks = [&](const QString &projectId) {
        for (const Task *task : model.tasksOfProject(projectId))
            cascaded.emplace_back(pathOf(kTasks, task->id), projectNotFound(projectId));
    };

    applying = true;
    for (const QString &path : std::as_const(paths)) {
        clearFileProblem(path);
        orphans.remove(path);
        newer.remove(path);
        unreadable.remove(path);
        const std::optional<FileRef> ref = refOf(path);
        if (!ref)
            continue;
        switch (ref->kind) {
        case FileKind::Workspace:
            setFileProblem(path, QCoreApplication::translate(
                                     "Store", "was removed, so this folder is no longer a workspace"));
            break;
        case FileKind::Group:
            for (const Project *project : model.projectsOfGroup(ref->id)) {
                cascaded.emplace_back(pathOf(kProjects, project->id), groupNotFound(ref->id));
                collectTasks(project->id);
            }
            model.removeGroup(ref->id);
            break;
        case FileKind::Project:
            collectTasks(ref->id);
            model.removeProject(ref->id);
            break;
        case FileKind::Task:
            model.removeTask(ref->id);
            break;
        case FileKind::InboxEntry:
            model.removeInboxEntry(ref->id);
            break;
        case FileKind::FocusGroup:
            model.removeFocusGroup(ref->id);
            break;
        }
    }
    applying = false;

    for (const auto &[path, message] : cascaded) {
        if (QFileInfo::exists(filePath(dir, path))) {
            setFileProblem(path, message);
            orphans.insert(path);
        }
    }
    notifyProblems();
}

void Store::Private::forgetLocalWrites(const QStringList &paths)
{
    if (!writer)
        return;
    for (const QString &path : paths) {
        writer->discard(path);
        if (writeProblems.erase(path) > 0)
            problemsDirty = true;
    }
}

void Store::Private::onConflictCopies(const QStringList &copies)
{
    if (copies == conflictCopies)
        return;
    conflictCopies = copies;
    emit q->conflictsChanged();
}

void Store::Private::flushWriter()
{
    if (!writer)
        return;
    writer->flush();
    for (int attempt = 1; attempt < kFlushAttempts && writer->pending(); ++attempt) {
        QThread::msleep(kFlushPause);
        writer->flush();
    }
    if (writer->pending())
        retryTimer.start();
}

void Store::Private::stop(bool notify)
{
    retryTimer.stop();
    if (writer) {
        // Without notify the Store is being destroyed: nothing is reported.
        if (!notify)
            QObject::disconnect(writer, nullptr, q, nullptr);
        flushWriter();
        retryTimer.stop();
    }
    delete watcher;
    watcher = nullptr;
    delete writer;
    writer = nullptr;

    dir.clear();
    lastResult = {};
    newer.clear();
    unreadable.clear();
    orphans.clear();
    const bool hadProblems = !fileProblems.empty() || !writeProblems.empty();
    fileProblems.clear();
    writeProblems.clear();
    refused.clear();
    problemsDirty = false;
    const bool hadConflicts = !conflictCopies.isEmpty();
    conflictCopies.clear();
    if (notify && hadProblems)
        emit q->problemsChanged();
    if (notify && hadConflicts)
        emit q->conflictsChanged();
}

Store::Store(Model &model, QObject *parent) : QObject(parent), d(std::make_unique<Private>(model))
{
    d->q = this;

    d->retryTimer.setSingleShot(true);
    d->retryTimer.setInterval(kRetryInterval);
    connect(&d->retryTimer, &QTimer::timeout, this, [this] {
        if (!d->writer)
            return;
        d->writer->flush();
        if (d->writer->pending())
            d->retryTimer.start();
    });

    const auto on = [this](const QString &subfolder) {
        return [this, subfolder](const QString &id) { d->entitySignal(subfolder, id); };
    };
    connect(&model, &Model::groupAdded, this, on(kGroups));
    connect(&model, &Model::groupChanged, this, on(kGroups));
    connect(&model, &Model::groupRemoved, this, on(kGroups));
    connect(&model, &Model::projectAdded, this, on(kProjects));
    connect(&model, &Model::projectChanged, this, on(kProjects));
    connect(&model, &Model::projectRemoved, this, on(kProjects));
    connect(&model, &Model::taskAdded, this, on(kTasks));
    connect(&model, &Model::taskChanged, this, on(kTasks));
    connect(&model, &Model::taskRemoved, this, on(kTasks));
    connect(&model, &Model::inboxEntryAdded, this, on(kInbox));
    connect(&model, &Model::inboxEntryChanged, this, on(kInbox));
    connect(&model, &Model::inboxEntryRemoved, this, on(kInbox));
    connect(&model, &Model::focusGroupAdded, this, on(kFocus));
    connect(&model, &Model::focusGroupChanged, this, on(kFocus));
    connect(&model, &Model::focusGroupRemoved, this, on(kFocus));
    connect(&model, &Model::workspaceChanged, this, [this] { d->workspaceSignal(); });
    // modelReset comes from loading, which writes nothing.
}

Store::~Store()
{
    d->stop(false);
}

LoadResult Store::open(const QString &dir)
{
    // A refused folder leaves the model, dir() and lastResult() as they were.
    LoadResult refused;
    if (!store::isWorkspace(dir)) {
        refused.error = tr("%1 is not a Mirante Pages workspace: it has no %2 file.")
                            .arg(QDir::toNativeSeparators(dir), store::workspaceFileName());
        return refused;
    }
    const QStringList newer = store::newerFiles(dir);
    if (!newer.isEmpty()) {
        refused.error = tr("%1 was written by a newer version of Mirante Pages. Update the app to open it. "
                           "Newer files: %2")
                            .arg(QDir::toNativeSeparators(dir), newer.join(QStringLiteral(", ")));
        return refused;
    }

    d->stop(true);

    // The writer does not exist yet, so loading writes nothing.
    Loaded loaded = loadFolder(dir, d->model);
    d->dir = dir;
    d->lastResult.opened = true;
    d->lastResult.problems = loaded.problems;
    d->lastResult.conflictCopies = store::conflictCopies(dir);
    for (const LoadProblem &problem : loaded.problems)
        d->fileProblems[problem.file] = problem.message;
    d->newer = std::move(loaded.newer);
    d->unreadable = std::move(loaded.unreadable);
    d->orphans = std::move(loaded.orphans);
    d->conflictCopies = d->lastResult.conflictCopies;

    // The sample, as a resource, is read-only.
    if (!dir.startsWith(QLatin1Char(':'))) {
        d->writer = new FileWriter(dir, this);
        d->writer->setDelay(d->writeDelay);
        FileWriter *writer = d->writer;
        d->watcher = new FolderWatcher(
            dir,
            [writer](const QString &relPath, const QByteArray &content) {
                return writer->isOwnWrite(relPath, content);
            },
            this);
        d->watcher->setDelay(d->reloadDelay);

        connect(writer, &FileWriter::writeFailed, this, [this](const QString &relPath, const QString &message) {
            d->writeProblems[relPath] = tr("could not be saved: %1").arg(message);
            d->problemsDirty = true;
            d->retryTimer.start();
            d->notifyProblems();
        });
        connect(writer, &FileWriter::written, this, [this](const QString &relPath) {
            // What this app wrote replaces whatever was wrong with the file.
            if (d->writeProblems.erase(relPath) > 0)
                d->problemsDirty = true;
            d->clearFileProblem(relPath);
            d->orphans.remove(relPath);
            d->notifyProblems();
        });
        connect(d->watcher, &FolderWatcher::filesChanged, this, [this](const QStringList &relPaths) {
            d->forgetLocalWrites(relPaths);
            d->reloadFiles(relPaths);
        });
        connect(d->watcher, &FolderWatcher::filesRemoved, this, [this](const QStringList &relPaths) {
            d->forgetLocalWrites(relPaths);
            d->removeFiles(relPaths);
        });
        connect(d->watcher, &FolderWatcher::conflictCopiesChanged, this,
                [this](const QStringList &relPaths) { d->onConflictCopies(relPaths); });
        d->watcher->start();
    }

    d->problemsDirty = false;
    emit problemsChanged();
    emit conflictsChanged();
    return d->lastResult;
}

void Store::close()
{
    d->stop(true);
    d->model.reset({});
}

QString Store::dir() const { return d->dir; }

bool Store::isReadOnly() const { return d->writer == nullptr; }

const LoadResult &Store::lastResult() const { return d->lastResult; }

void Store::flush()
{
    d->flushWriter();
}

void Store::setWriteDelay(int ms)
{
    d->writeDelay = std::max(0, ms);
    if (d->writer)
        d->writer->setDelay(d->writeDelay);
}

void Store::setReloadDelay(int ms)
{
    d->reloadDelay = std::max(0, ms);
    if (d->watcher)
        d->watcher->setDelay(d->reloadDelay);
}

std::vector<LoadProblem> Store::problems() const
{
    // One problem per file: a failed write first, then the file's own.
    std::map<QString, QString> byFile;
    for (const auto &[file, message] : d->fileProblems) {
        byFile[file] = d->refused.contains(file)
            ? tr("%1; changes to it are not saved").arg(message)
            : message;
    }
    for (const QString &file : std::as_const(d->refused)) {
        if (byFile.count(file) == 0)
            byFile[file] = tr("changes to it are not saved");
    }
    for (const auto &[file, message] : d->writeProblems)
        byFile[file] = message;

    std::vector<LoadProblem> problems;
    for (const auto &[file, message] : byFile)
        problems.push_back({file, message});
    return problems;
}

std::vector<Store::Conflict> Store::conflicts() const
{
    std::vector<Conflict> result;
    for (const QString &copy : std::as_const(d->conflictCopies)) {
        const QString file = originalPath(copy);
        if (!file.isEmpty())
            result.push_back({file, copy});
    }
    std::sort(result.begin(), result.end(), [](const Conflict &a, const Conflict &b) { return a.copy < b.copy; });
    return result;
}

void Store::keepCurrent(const Conflict &conflict)
{
    if (!d->writer || !d->conflictCopies.contains(conflict.copy))
        return;
    d->writer->schedule(conflict.copy, std::nullopt);
    d->flushWriter();
    if (QFileInfo::exists(filePath(d->dir, conflict.copy)))
        return;   // reported through writeFailed
    QStringList copies = d->conflictCopies;
    copies.removeAll(conflict.copy);
    d->onConflictCopies(copies);
}

void Store::useCopy(const Conflict &conflict)
{
    if (!d->writer || !d->conflictCopies.contains(conflict.copy) || originalPath(conflict.copy) != conflict.file)
        return;
    const std::optional<FileRef> ref = refOf(conflict.file);
    if (!ref)
        return;

    // The copy is read and checked first. A copy that cannot be used stays,
    // with a problem.
    const auto unusable = [this, &conflict](const QString &message) {
        d->setFileProblem(conflict.copy, tr("cannot be used: %1").arg(message));
        d->notifyProblems();
    };
    QFile copy(filePath(d->dir, conflict.copy));
    if (!copy.open(QIODevice::ReadOnly)) {
        unusable(copy.errorString());
        return;
    }
    const QByteArray content = copy.readAll();
    copy.close();
    QString message;
    const std::optional<QJsonObject> json = parseFile(content, ref->kind, &message);
    if (!json) {
        unusable(message);
        return;
    }
    bool usable = false;
    switch (ref->kind) {
    case FileKind::Workspace: usable = WorkspaceInfo::fromJson(*json, &message).has_value(); break;
    case FileKind::Group: usable = entityOf<Group>(*json, ref->id, &message).has_value(); break;
    case FileKind::Project: usable = entityOf<Project>(*json, ref->id, &message).has_value(); break;
    case FileKind::Task: usable = entityOf<Task>(*json, ref->id, &message).has_value(); break;
    case FileKind::InboxEntry: usable = entityOf<InboxEntry>(*json, ref->id, &message).has_value(); break;
    case FileKind::FocusGroup: usable = entityOf<FocusGroup>(*json, ref->id, &message).has_value(); break;
    }
    if (!usable) {
        unusable(message);
        return;
    }

    // Pending local writes go first, so none of them lands on the copy's content.
    d->flushWriter();
    d->writer->schedule(conflict.file, content);
    d->flushWriter();
    QFile written(filePath(d->dir, conflict.file));
    if (!written.open(QIODevice::ReadOnly) || written.readAll() != content)
        return;   // reported through writeFailed
    written.close();
    d->writer->schedule(conflict.copy, std::nullopt);
    d->flushWriter();

    // The writer recorded the content as its own, so the watcher will not
    // report it: apply it here.
    d->reloadFiles({conflict.file});

    if (QFileInfo::exists(filePath(d->dir, conflict.copy)))
        return;   // reported through writeFailed
    QStringList copies = d->conflictCopies;
    copies.removeAll(conflict.copy);
    d->onConflictCopies(copies);
}

bool Store::canChange(const QString &relPath) const
{
    return !d->writer || !d->keptAsIs(relPath);
}

bool Store::hasUnsavedChanges() const
{
    return d->writer && d->writer->pending();
}

} // namespace mirantepages

namespace mirantepages::store {

// Adapted from mirante-core src/core/Store.cpp, createWorkspace() and
// writeWorkspaceFile(). Unlike Mirante, a folder that is already a workspace
// is refused, and the file gets one profile, as the model reads it.
bool createWorkspace(const QString &dir, const QString &name, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (dir.isEmpty() || !QFileInfo(dir).isDir())
        return fail(QCoreApplication::translate("Store", "the folder does not exist"));
    if (isWorkspace(dir))
        return fail(QCoreApplication::translate("Store", "the folder is already a workspace"));

    // The same profile as a workspace that lists none, so its logins are
    // kept under the same name.
    Profile profile;
    profile.id = QStringLiteral("default");
    profile.name = QCoreApplication::translate("Store", "Default");
    WorkspaceInfo info;
    info.id = edits::newId();
    info.name = name;
    info.profiles = {profile};
    info.defaultProfile = profile.id;

    QSaveFile file(filePath(dir, kWorkspaceFile));
    if (!file.open(QIODevice::WriteOnly))
        return fail(file.errorString());
    file.write(toBytes(withSchemaVersion(info.toJson())));
    if (!file.commit())
        return fail(file.errorString());
    return true;
}

} // namespace mirantepages::store
