#include "platform/base/RealPath.h"

#include <QDir>
#include <QFileInfo>

#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mirantepages::platform {

namespace {

// Closes the handle whatever way realPath() returns.
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle()
    {
        if (value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
};

} // namespace

// QFileInfo::canonicalFilePath() follows only what Qt calls a symbolic link,
// and since Qt 6 a junction is not one (see QFileInfo::isJunction()). The
// system resolves every kind of link when it opens the file, and tells the
// path it opened.
QString realPath(const QString &path)
{
    if (path.isEmpty())
        return {};
    const QString absolute = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    Handle file;
    // FILE_FLAG_BACKUP_SEMANTICS lets it open a folder; no access is asked
    // for, only the name.
    file.value = CreateFileW(reinterpret_cast<const wchar_t *>(absolute.utf16()), 0,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (file.value == INVALID_HANDLE_VALUE)
        return {};
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD length = GetFinalPathNameByHandleW(file.value, buffer.data(), static_cast<DWORD>(buffer.size()),
                                             FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (length >= buffer.size()) {
        buffer.resize(length);
        length = GetFinalPathNameByHandleW(file.value, buffer.data(), static_cast<DWORD>(buffer.size()),
                                           FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    }
    if (length == 0 || length >= buffer.size())
        return {};
    QString result = QString::fromWCharArray(buffer.data(), static_cast<qsizetype>(length));
    // The answer is a long path: "\\?\C:\..." or "\\?\UNC\server\share\...".
    if (result.startsWith(QStringLiteral("\\\\?\\UNC\\")))
        result = QStringLiteral("\\\\") + result.mid(8);
    else if (result.startsWith(QStringLiteral("\\\\?\\")))
        result = result.mid(4);
    return QDir::cleanPath(QDir::fromNativeSeparators(result));
}

} // namespace mirantepages::platform
