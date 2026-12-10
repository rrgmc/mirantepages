#include "plugins/PluginArchive.h"

#include "plugins/Miniz.h"
#include "plugins/PluginRules.h"

#include <QSet>
#include <QStringList>

#include <vector>

namespace mirantepages::plugins {

namespace {

using detail::tr;

constexpr mz_uint16 kStored = 0;
constexpr mz_uint16 kDeflated = 8;

// The Unix file type bits of the external attributes, and a symbolic link's.
constexpr mz_uint32 kUnixTypeMask = 0170000;
constexpr mz_uint32 kUnixSymLink = 0120000;

// Ends the reader whatever way readArchive() returns.
struct Reader {
    mz_zip_archive zip{};
    bool open = false;
    ~Reader()
    {
        if (open)
            mz_zip_reader_end(&zip);
    }
};

struct FileEntry {
    mz_uint index;
    QString name;
    qint64 size;
};

PluginSnapshotPtr refused(std::shared_ptr<PluginSnapshot> snapshot, const QString &error)
{
    snapshot->error = error;
    snapshot->files.clear();
    return snapshot;
}

} // namespace

PluginSnapshotPtr readArchive(const QByteArray &bytes, const QString &path, const PluginVersion &appVersion)
{
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->source = PluginSnapshot::Source::Installed;
    snapshot->path = path;
    snapshot->bytes = bytes;

    if (bytes.size() > kMaxArchiveBytes)
        return refused(snapshot, tr("The plugin file is larger than 20 MB."));

    Reader reader;
    // miniz reads from the QByteArray, which snapshot->bytes keeps alive.
    if (!mz_zip_reader_init_mem(&reader.zip, snapshot->bytes.constData(), static_cast<size_t>(bytes.size()), 0))
        return refused(snapshot, tr("The file is not a plugin: it is not a zip archive."));
    reader.open = true;

    const mz_uint count = mz_zip_reader_get_num_files(&reader.zip);
    if (count > static_cast<mz_uint>(kMaxEntries))
        return refused(snapshot, detail::tooManyEntries());

    // Every entry is checked before any is extracted, so a refused archive
    // costs no unpacking.
    QStringList names;
    QSet<QString> unique;
    std::vector<FileEntry> files;
    qint64 total = 0;
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&reader.zip, i, &stat))
            return refused(snapshot, tr("The plugin file is damaged."));

        // The real length: the stat's copy of the name is cut at 511 bytes.
        const mz_uint length = mz_zip_reader_get_filename(&reader.zip, i, nullptr, 0) - 1;
        QByteArray raw(static_cast<qsizetype>(length) + 1, '\0');
        mz_zip_reader_get_filename(&reader.zip, i, raw.data(), length + 1);
        raw.chop(1);

        const detail::EntryName name = detail::checkEntryName(raw);
        if (!name.error.isEmpty())
            return refused(snapshot, name.error);
        const QString key = name.folder ? name.name.chopped(1) : name.name;
        if (unique.contains(key))
            return refused(snapshot, tr("The entry %1 appears twice.").arg(key));
        unique.insert(key);

        if (stat.m_method != kStored && stat.m_method != kDeflated)
            return refused(snapshot, tr("The entry %1 is compressed with a method other than deflate.").arg(name.name));
        if (stat.m_is_encrypted)
            return refused(snapshot, tr("The entry %1 is encrypted.").arg(name.name));
        if (!stat.m_is_supported)
            return refused(snapshot, tr("The entry %1 is stored in a way the app cannot read.").arg(name.name));
        // Only Unix tools set these bits; elsewhere they are zero.
        if (((stat.m_external_attr >> 16) & kUnixTypeMask) == kUnixSymLink)
            return refused(snapshot, tr("The entry %1 is a symbolic link.").arg(name.name));

        if (stat.m_uncomp_size > static_cast<mz_uint64>(kMaxEntryBytes))
            return refused(snapshot, detail::entryTooLarge(name.name));
        total += static_cast<qint64>(stat.m_uncomp_size);
        if (total > kMaxTotalBytes)
            return refused(snapshot, detail::totalTooLarge());

        names.append(name.name);
        if (name.folder)
            continue;

        // miniz returns without unpacking an entry it takes for a folder, or
        // one with no data, and reads a stored entry's declared unpacked size
        // from the archive: each must declare what it holds.
        const bool lies = ((stat.m_is_directory || stat.m_comp_size == 0) && stat.m_uncomp_size != 0)
                          || (stat.m_method == kStored && stat.m_comp_size != stat.m_uncomp_size);
        if (lies)
            return refused(snapshot, tr("The entry %1 does not unpack to the size its header declares.").arg(name.name));
        files.push_back({i, name.name, static_cast<qint64>(stat.m_uncomp_size)});
    }

    for (const FileEntry &file : files) {
        // Unpacked into a buffer of the declared size: miniz fails when the
        // data is longer or shorter, or its checksum differs.
        QByteArray content(file.size, '\0');
        if (file.size > 0
            && !mz_zip_reader_extract_to_mem(&reader.zip, file.index, content.data(), static_cast<size_t>(file.size), 0))
            return refused(snapshot,
                           tr("The entry %1 is damaged, or does not unpack to the size its header declares.").arg(file.name));
        snapshot->files.emplace(file.name, std::move(content));
    }

    detail::finishSnapshot(*snapshot, names, appVersion, true);
    if (!snapshot->error.isEmpty())
        snapshot->files.clear();
    return snapshot;
}

} // namespace mirantepages::plugins
