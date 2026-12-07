// Adapted from mirante-core src/core/Store.cpp.
#include "core/Store.h"

#include "core/ConflictNames.h"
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
#include <QSet>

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
const QString kWorkspaceFile = QStringLiteral("workspace.mirantepages");
const QString kJson = QStringLiteral(".json");

// The subfolders of a workspace, each with one kind of entity file.
struct Subfolder
{
    QString name;
    FileKind kind;
};

const std::array<Subfolder, 4> &subfolders()
{
    static const std::array<Subfolder, 4> all = {{
        {kGroups, FileKind::Group},
        {kProjects, FileKind::Project},
        {kTasks, FileKind::Task},
        {kInbox, FileKind::InboxEntry},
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

// Reads, parses and migrates the content of one file. Returns the content
// without schemaVersion, or nullopt and a message.
std::optional<QJsonObject> parseFile(const QByteArray &bytes, FileKind kind, QString *message)
{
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

// What loading a folder found, beyond the entities it puts in the model.
struct Loaded
{
    std::vector<LoadProblem> problems;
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
            loaded->problems.push_back(
                {path, QCoreApplication::translate("Store", "cannot be read: %1").arg(file.errorString())});
            continue;
        }
        QString message;
        std::optional<QJsonObject> json = parseFile(file.readAll(), subfolder.kind, &message);
        if (!json) {
            loaded->problems.push_back({path, message});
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
            loaded->problems.push_back({file.path, message});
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
        if (kept.contains(parent))
            result.push_back(std::move(entity));
        else
            loaded->problems.push_back({pathOf(subfolder, entity.id), message(parent)});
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
        loaded->problems.push_back(
            {kWorkspaceFile, QCoreApplication::translate("Store", "cannot be read: %1").arg(file.errorString())});
        return std::nullopt;
    }
    QString message;
    const std::optional<QJsonObject> json = parseFile(file.readAll(), FileKind::Workspace, &message);
    if (!json) {
        loaded->problems.push_back({kWorkspaceFile, message});
        return std::nullopt;
    }
    std::optional<WorkspaceInfo> info = WorkspaceInfo::fromJson(*json, &message);
    if (!info)
        loaded->problems.push_back({kWorkspaceFile, message});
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

} // namespace

namespace store {

QString workspaceFileName() { return kWorkspaceFile; }

bool isIgnored(const QString &fileName) { return ignoredName(fileName); }

bool isEntityFile(const QString &fileName) { return entityFileName(fileName); }

// T0 stub. Task T1 implements it.
std::optional<QJsonObject> fileFor(const Model &, const QString &) { return std::nullopt; }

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
    Loaded loaded;
    const auto &folders = subfolders();

    std::optional<WorkspaceInfo> workspace = readWorkspaceFile(dir, &loaded);
    std::vector<Group> groups = parse<Group>(readFolder(dir, folders[0], &loaded), &loaded);
    std::vector<Project> projects = parse<Project>(readFolder(dir, folders[1], &loaded), &loaded);
    std::vector<Task> tasks = parse<Task>(readFolder(dir, folders[2], &loaded), &loaded);
    std::vector<InboxEntry> inbox = parse<InboxEntry>(readFolder(dir, folders[3], &loaded), &loaded);

    // A project whose group is missing is left out, and so is a task whose
    // project is missing or was left out.
    QSet<QString> leftOutProjects = idsOf(projects);
    projects = withParent(
        std::move(projects), idsOf(groups), [](const Project &p) { return p.groupId; }, kProjects,
        [](const QString &group) {
            return QCoreApplication::translate("Store", "group \"%1\" not found").arg(group);
        },
        &loaded);
    leftOutProjects.subtract(idsOf(projects));
    tasks = withParent(
        std::move(tasks), idsOf(projects), [](const Task &t) { return t.projectId; }, kTasks,
        [&leftOutProjects](const QString &project) {
            return leftOutProjects.contains(project)
                ? QCoreApplication::translate("Store", "project \"%1\" was left out").arg(project)
                : QCoreApplication::translate("Store", "project \"%1\" not found").arg(project);
        },
        &loaded);

    std::sort(loaded.problems.begin(), loaded.problems.end(), [](const LoadProblem &a, const LoadProblem &b) {
        return a.file < b.file || (a.file == b.file && a.message < b.message);
    });

    ModelData data;
    if (workspace)
        data.workspace = std::move(*workspace);
    data.groups = std::move(groups);
    data.projects = std::move(projects);
    data.tasks = std::move(tasks);
    data.inbox = std::move(inbox);
    model.reset(std::move(data));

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
    std::map<QString, QJsonObject> files;
    for (const Group *group : model.groups()) {
        files.emplace(pathOf(kGroups, group->id), withSchemaVersion(group->toJson()));
        for (const Project *project : model.projectsOfGroup(group->id)) {
            files.emplace(pathOf(kProjects, project->id), withSchemaVersion(project->toJson()));
            for (const Task *task : model.tasksOfProject(project->id))
                files.emplace(pathOf(kTasks, task->id), withSchemaVersion(task->toJson()));
        }
    }
    for (const InboxEntry *entry : model.inboxEntries())
        files.emplace(pathOf(kInbox, entry->id), withSchemaVersion(entry->toJson()));
    // A workspace without an id was never read from a file.
    if (!model.workspace().id.isEmpty())
        files.emplace(kWorkspaceFile, withSchemaVersion(model.workspace().toJson()));
    return files;
}

// QJsonObject keeps its keys sorted, so the output has sorted keys.
QByteArray toBytes(const QJsonObject &json) { return QJsonDocument(json).toJson(QJsonDocument::Indented); }

} // namespace store

struct Store::Private {
    explicit Private(Model &model) : model(model) {}
    Model &model;
    QString dir;
    LoadResult lastResult;
    // T1: the FileWriter, the FolderWatcher and the conflicts.
};

Store::Store(Model &model, QObject *parent) : QObject(parent), d(std::make_unique<Private>(model)) {}
Store::~Store() = default;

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

    // M2: stop the writer and the watcher of the previous folder here.
    d->lastResult = store::load(dir, d->model);
    d->dir = dir;
    // M2: start writing and watching unless the folder is read-only.
    return d->lastResult;
}

void Store::close()
{
    d->dir.clear();
    d->lastResult = {};
    d->model.reset({});
}

QString Store::dir() const { return d->dir; }

// T0 stub: writes nothing yet. Task T1 implements writing.
bool Store::isReadOnly() const { return true; }

const LoadResult &Store::lastResult() const { return d->lastResult; }

// T0 stubs. Task T1 implements these.
void Store::flush() {}
void Store::setWriteDelay(int) {}
void Store::setReloadDelay(int) {}
std::vector<LoadProblem> Store::problems() const { return d->lastResult.problems; }
std::vector<Store::Conflict> Store::conflicts() const { return {}; }
void Store::keepCurrent(const Conflict &) {}
void Store::useCopy(const Conflict &) {}

} // namespace mirantepages
