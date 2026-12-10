#include "plugins/PluginFolder.h"

#include "plugins/PluginArchive.h"
#include "plugins/PluginRules.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

#include <vector>

namespace mirantepages::plugins {

namespace {

using detail::tr;

struct FileEntry {
    QString path;   // on disk
    QString name;   // in the snapshot, "/" between segments
    qint64 size;
};

PluginSnapshotPtr refused(std::shared_ptr<PluginSnapshot> snapshot, const QString &error)
{
    snapshot->error = error;
    snapshot->files.clear();
    return snapshot;
}

} // namespace

PluginSnapshotPtr readFolder(const QString &dir, const PluginVersion &appVersion)
{
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->source = PluginSnapshot::Source::Debugging;
    snapshot->path = dir;

    const QFileInfo top(dir);
    if (!top.isDir())
        return refused(snapshot, tr("The folder %1 does not exist.").arg(QDir::toNativeSeparators(dir)));

    // Walked one folder at a time, so hidden folders are never entered and
    // every name and size is checked before any file is read.
    QStringList names;
    std::vector<FileEntry> files;
    qint64 total = 0;
    QStringList pending{QString()};
    while (!pending.isEmpty()) {
        const QString prefix = pending.takeFirst();
        QDirIterator it(top.absoluteFilePath() + u'/' + prefix,
                        QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        while (it.hasNext()) {
            it.next();
            const QFileInfo info = it.fileInfo();
            if (info.fileName().startsWith(u'.'))
                continue;
            QString name = prefix + info.fileName();
            if (info.isSymLink() || info.isJunction())
                return refused(snapshot, tr("%1 is a symbolic link.").arg(name));
            if (info.isDir())
                name += u'/';

            const detail::EntryName checked = detail::checkEntryName(name.toUtf8());
            if (!checked.error.isEmpty())
                return refused(snapshot, checked.error);
            names.append(name);
            if (names.size() > kMaxEntries)
                return refused(snapshot, detail::tooManyEntries());

            if (info.isDir()) {
                pending.append(name);
                continue;
            }
            if (!info.isFile())
                return refused(snapshot, tr("%1 is not a file or a folder.").arg(name));
            if (info.size() > kMaxEntryBytes)
                return refused(snapshot, detail::entryTooLarge(name));
            total += info.size();
            if (total > kMaxTotalBytes)
                return refused(snapshot, detail::totalTooLarge());
            files.push_back({info.absoluteFilePath(), name, info.size()});
        }
    }

    for (const FileEntry &file : files) {
        QFile in(file.path);
        if (!in.open(QIODevice::ReadOnly))
            return refused(snapshot, tr("Could not read %1: %2").arg(file.name, in.errorString()));
        // One byte more than the size seen, to notice a file that grew.
        QByteArray content = in.read(file.size + 1);
        if (content.size() != file.size)
            return refused(snapshot, tr("%1 changed while it was being read.").arg(file.name));
        snapshot->files.emplace(file.name, std::move(content));
    }

    detail::finishSnapshot(*snapshot, names, appVersion, false);
    if (!snapshot->error.isEmpty())
        snapshot->files.clear();
    return snapshot;
}

} // namespace mirantepages::plugins
