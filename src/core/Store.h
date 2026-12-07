// Adapted from mirante-core src/core/Store.h.
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <map>
#include <memory>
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
// Reads dir into model with one reset(). Does not check isWorkspace or newerFiles.
LoadResult load(const QString &dir, Model &model);
// Every file of the model, by relative path, each with its schemaVersion.
std::map<QString, QJsonObject> serialise(const Model &model);
// Indented JSON; QJsonObject already keeps keys sorted.
QByteArray toBytes(const QJsonObject &json);
} // namespace store

// Loads a workspace folder into the model. See docs/data-model.md#files.
class Store : public QObject {
    Q_OBJECT
public:
    explicit Store(Model &model, QObject *parent = nullptr);
    ~Store() override;

    // Checks isWorkspace and newerFiles, then loads. The model is unchanged on failure.
    // A dir starting with ":" (the sample) is always read-only.
    LoadResult open(const QString &dir);
    void close();                     // empties the model
    QString dir() const;              // empty when closed
    bool isReadOnly() const;          // true in M1
    const LoadResult &lastResult() const;
    // M2: writing with FileWriter, watching with FolderWatcher, conflicts.

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
