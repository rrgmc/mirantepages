#include "plugins/PluginPacker.h"

#include "plugins/Miniz.h"
#include "plugins/PluginArchive.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginRules.h"

#include <QDir>
#include <QSaveFile>

#include <ctime>

namespace mirantepages::plugins {

namespace {

using detail::tr;

constexpr mz_uint kLevel = 6;

// Frees the writer and its heap buffer whatever way pack() returns.
struct Writer {
    mz_zip_archive zip{};
    bool open = false;
    void *buffer = nullptr;
    ~Writer()
    {
        if (buffer)
            mz_free(buffer);
        if (open)
            mz_zip_writer_end(&zip);
    }
};

// miniz turns a time_t into a DOS date and time with localtime(), so the
// time_t of 1980-01-01 00:00 in the local time zone gives that DOS time on
// every computer, whatever its zone.
MZ_TIME_T fixedTime()
{
    std::tm local{};
    local.tm_year = 1980 - 1900;
    local.tm_mon = 0;
    local.tm_mday = 1;
    local.tm_isdst = -1;
    return std::mktime(&local);
}

} // namespace

QString pack(const QString &dir, const QString &target, const PluginVersion &appVersion)
{
    const PluginSnapshotPtr snapshot = readFolder(dir, appVersion);
    if (!snapshot->error.isEmpty())
        return snapshot->error;

    const QString failed = tr("Could not pack the plugin.");
    Writer writer;
    if (!mz_zip_writer_init_heap(&writer.zip, 0, 0))
        return failed;
    writer.open = true;

    MZ_TIME_T time = fixedTime();
    // The map is sorted by name, so the entries are too.
    for (const auto &[name, content] : snapshot->files) {
        const QByteArray utf8 = name.toUtf8();
        if (!mz_zip_writer_add_mem_ex_v2(&writer.zip, utf8.constData(), content.constData(),
                                         static_cast<size_t>(content.size()), nullptr, 0, kLevel, 0, 0, &time,
                                         nullptr, 0, nullptr, 0))
            return failed;
    }

    size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&writer.zip, &writer.buffer, &size))
        return failed;
    // Files that do not compress can make an archive too large to install.
    if (size > static_cast<size_t>(kMaxArchiveBytes))
        return tr("The packed plugin would be larger than 20 MB.");

    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly)
        || out.write(static_cast<const char *>(writer.buffer), static_cast<qint64>(size)) != static_cast<qint64>(size)
        || !out.commit())
        return tr("Could not write %1: %2").arg(QDir::toNativeSeparators(target), out.errorString());
    return {};
}

} // namespace mirantepages::plugins
