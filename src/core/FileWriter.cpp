// Adapted from mirante-core src/core/FileWriter.cpp.
#include "core/FileWriter.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QTimer>

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

constexpr int kDefaultDelay = 500;

QByteArray hashOf(const QByteArray &content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha1);
}

// Writes content to path, making missing folders. Returns an error message,
// or an empty string on success.
QString writeFile(const QString &path, const QByteArray &content)
{
    const QString folder = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(folder))
        return QCoreApplication::translate("FileWriter", "Could not create the folder %1")
            .arg(QDir::toNativeSeparators(folder));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return file.errorString();
    if (file.write(content) != content.size()) {
        const QString message = file.errorString();
        file.cancelWriting();
        return message;
    }
    if (!file.commit())
        return file.errorString();
    return {};
}

// Deletes path. A file that is already gone counts as deleted.
QString deleteFile(const QString &path)
{
    QFile file(path);
    if (!file.exists() || file.remove())
        return {};
    return file.errorString();
}

// One pending write. nullopt deletes the file.
struct Write {
    QString relPath;
    std::optional<QByteArray> content;
};

} // namespace

struct FileWriter::Private {
    QDir dir;
    QTimer timer;
    // Writes not done yet, in the order they were last scheduled. Each path
    // is in it at most once.
    std::vector<Write> pending;
    // The SHA-1 hash of what was last written to each relative path. A
    // deleted file has the hash of an empty content.
    std::map<QString, QByteArray> hashes;
    // Paths whose failure has been reported and has not succeeded since.
    QSet<QString> reported;
};

FileWriter::FileWriter(const QString &dir, QObject *parent) : QObject(parent), d(std::make_unique<Private>())
{
    d->dir = QDir(dir);
    d->timer.setSingleShot(true);
    d->timer.setInterval(kDefaultDelay);
    connect(&d->timer, &QTimer::timeout, this, &FileWriter::flush);
}

FileWriter::~FileWriter() = default;

void FileWriter::setDelay(int ms)
{
    d->timer.setInterval(std::max(0, ms));
}

void FileWriter::schedule(const QString &relPath, std::optional<QByteArray> content)
{
    // A later call replaces the pending one and moves it to the end, so the
    // writes happen in the order last scheduled.
    d->pending.erase(std::remove_if(d->pending.begin(), d->pending.end(),
                                    [&relPath](const Write &write) { return write.relPath == relPath; }),
                     d->pending.end());
    d->pending.push_back({relPath, std::move(content)});
    d->timer.start();
}

void FileWriter::flush()
{
    d->timer.stop();

    // Take the pending writes out first, so that a slot connected to the
    // signals below can schedule new writes without disturbing this loop.
    std::vector<Write> work;
    work.swap(d->pending);

    std::vector<QString> succeeded;
    std::vector<std::pair<QString, QString>> failed;
    for (Write &write : work) {
        const QString path = d->dir.filePath(write.relPath);
        const QString error = write.content ? writeFile(path, *write.content) : deleteFile(path);
        if (error.isEmpty()) {
            d->hashes[write.relPath] = hashOf(write.content.value_or(QByteArray()));
            d->reported.remove(write.relPath);
            succeeded.push_back(write.relPath);
        } else {
            if (!d->reported.contains(write.relPath)) {
                d->reported.insert(write.relPath);
                failed.emplace_back(write.relPath, error);
            }
            // Kept for the next flush, in its place.
            d->pending.push_back(std::move(write));
        }
    }

    for (const auto &[relPath, message] : failed)
        emit writeFailed(relPath, message);
    for (const QString &relPath : succeeded)
        emit written(relPath);
}

bool FileWriter::pending() const
{
    return !d->pending.empty();
}

bool FileWriter::isOwnWrite(const QString &relPath, const QByteArray &content) const
{
    const auto it = d->hashes.find(relPath);
    return it != d->hashes.end() && it->second == hashOf(content);
}

// Review stubs. The core fix task implements these.
bool FileWriter::isPending(const QString &) const { return false; }
void FileWriter::discard(const QString &) {}

} // namespace mirantepages
