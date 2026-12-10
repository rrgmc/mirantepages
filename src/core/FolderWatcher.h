// Adapted from mirante-core src/core/FolderWatcher.h.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

namespace mirantepages {

// Watches the workspace folder for changes made by others: another app
// instance or a sync tool. See docs/data-model.md#files and
// docs/plans/m2-editing-and-sync.md#folderwatcher.
//
// It watches the top folder, for workspace.mirantepages and its conflict
// copies, and the subfolders groups/, projects/, tasks/, inbox/ and focus/, also
// those made after it started. Paths in signals are relative to the
// workspace folder, such as "tasks/<id>.json". Ignored and conflict files
// follow store::isIgnored() and conflicts::originalOf().
class FolderWatcher : public QObject {
    Q_OBJECT
public:
    // Says whether a file's content is this app's own last write, so it is
    // not reported. FileWriter::isOwnWrite fits.
    using OwnWriteCheck = std::function<bool(const QString &relPath, const QByteArray &content)>;

    FolderWatcher(const QString &dir, OwnWriteCheck isOwnWrite, QObject *parent = nullptr);
    ~FolderWatcher() override;

    // The quiet time after the last change event before a scan. 300 ms by default.
    void setDelay(int ms);

    // Records the files present now, and starts watching. Changes before
    // this call are not reported, except conflict copies, which are reported
    // at once.
    void start();
    void stop();

signals:
    // Added or modified entity files, not counting own writes, conflict
    // copies and ignored files. Sorted.
    void filesChanged(const QStringList &relPaths);
    void filesRemoved(const QStringList &relPaths);
    // Every conflict copy present now, sorted, whenever that list changes.
    void conflictCopiesChanged(const QStringList &relPaths);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
