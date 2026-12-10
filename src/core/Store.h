// Adapted from mirante-core src/core/Store.h.
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace mirantepages {

class Model;

struct LoadProblem {
    QString file;      // relative to the workspace folder, with forward slashes
    QString message;   // through tr()
};

struct LoadResult {
    bool opened = false;
    QString error;                       // why it was not opened; empty when opened
    std::vector<LoadProblem> problems;   // files left out; sorted
    QStringList conflictCopies;          // relative paths, sorted; not read
};

namespace store {
QString workspaceFileName();                       // "workspace.mirantepages"
bool isWorkspace(const QString &dir);
QStringList newerFiles(const QString &dir);        // relative paths, sorted
QStringList conflictCopies(const QString &dir);    // relative paths, sorted
// Makes the folder a workspace by writing its workspace.mirantepages, with
// the name, a new id and one profile, "Default", which is the default. False,
// with the reason in error, when the folder does not exist, is already a
// workspace, or the file cannot be written. Other files in the folder are
// left as they are. Adapted from mirante-core's store::createWorkspace().
bool createWorkspace(const QString &dir, const QString &name, QString *error = nullptr);
// Reads dir into model with one reset(). Does not check isWorkspace or newerFiles.
LoadResult load(const QString &dir, Model &model);
// Every file of the model, by relative path, each with its schemaVersion.
std::map<QString, QJsonObject> serialise(const Model &model);
// Indented JSON; QJsonObject already keeps keys sorted.
QByteArray toBytes(const QJsonObject &json);
// Files that belong to the system, a sync tool or an editor rather than to
// the workspace: hidden files, lock files and files still being written,
// such as the temporary files of QSaveFile.
bool isIgnored(const QString &fileName);
// Whether a file of a subfolder holds an entity: "*.json" and not a conflict copy.
bool isEntityFile(const QString &fileName);
// The content of one file the model would write, such as "tasks/<id>.json"
// or "workspace.mirantepages", with schemaVersion. nullopt if the entity is
// gone or the path names no entity file. serialise() is built on it.
std::optional<QJsonObject> fileFor(const Model &model, const QString &relPath);
QString taskPath(const QString &taskId);          // "tasks/<id>.json"
QString inboxPath(const QString &entryId);        // "inbox/<id>.json"
QString focusPath(const QString &focusGroupId);   // "focus/<id>.json"
} // namespace store

// Keeps the model and the workspace folder in step: loads the folder, writes
// every change of the model through FileWriter, reloads external changes
// reported by FolderWatcher, and lists conflict copies. See
// docs/data-model.md#files and docs/plans/m2-editing-and-sync.md#store.
class Store : public QObject {
    Q_OBJECT
public:
    explicit Store(Model &model, QObject *parent = nullptr);
    ~Store() override;

    // Checks isWorkspace and newerFiles; the model is unchanged on failure.
    // Then flushes and stops the previous folder, loads dir, and writes and
    // watches it. A dir starting with ":" (the sample) is read-only: edits
    // change the model only.
    LoadResult open(const QString &dir);
    void close();                     // flushes, stops, empties the model
    QString dir() const;              // empty when closed
    bool isReadOnly() const;          // the sample, or closed
    const LoadResult &lastResult() const;
    void flush();                     // writes pending changes now; called before quitting

    void setWriteDelay(int ms);       // 500 by default; for tests
    void setReloadDelay(int ms);      // 300 by default; for tests

    // The current problems: of loading, of reloading and of failed writes,
    // sorted by file. Each file has at most one.
    std::vector<LoadProblem> problems() const;

    // Whether a change to the entity of relPath would be written: false for
    // a file of a newer schema version, or one that could not be read or
    // used, whose changes are refused. True when read-only, since then
    // nothing is written at all. Commands that change two files check both
    // first, so a refused write never leaves the other change alone.
    bool canChange(const QString &relPath) const;
    // Whether changes are still waiting to be written, after a flush: writes
    // that keep failing. The window warns before quitting.
    bool hasUnsavedChanges() const;

    // A conflict copy made by a sync tool, and the file it is a copy of.
    struct Conflict {
        QString file;   // relative, such as "tasks/<id>.json"
        QString copy;   // relative, the conflict copy
    };
    std::vector<Conflict> conflicts() const;      // sorted by copy
    void keepCurrent(const Conflict &conflict);   // deletes the copy
    // Writes the copy's content over the file, deletes the copy, and reloads
    // the file. A copy that cannot be used stays, with a problem.
    void useCopy(const Conflict &conflict);

signals:
    void problemsChanged();
    void conflictsChanged();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
