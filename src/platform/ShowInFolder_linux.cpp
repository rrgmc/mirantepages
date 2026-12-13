#include "platform/ShowInFolder.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

namespace mirantepages::platform {

namespace {

// How long the file manager has to answer before the folder opens instead.
constexpr int kAnswerMs = 3000;

// The file's address, with its commas escaped too, since dbus-send splits an
// array's items at commas.
QString fileUrl(const QString &path)
{
    return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded).replace(QLatin1Char(','), QLatin1String("%2C"));
}

// Asks the file manager through org.freedesktop.FileManager1.ShowItems, with
// dbus-send, so the app does not need Qt D-Bus. Whether it answered.
bool showItem(const QString &path)
{
    const QString dbusSend = QStandardPaths::findExecutable(QStringLiteral("dbus-send"));
    if (dbusSend.isEmpty())
        return false;
    QProcess process;
    process.start(dbusSend, {QStringLiteral("--session"), QStringLiteral("--print-reply"),
                             QStringLiteral("--dest=org.freedesktop.FileManager1"),
                             QStringLiteral("--type=method_call"), QStringLiteral("/org/freedesktop/FileManager1"),
                             QStringLiteral("org.freedesktop.FileManager1.ShowItems"),
                             QStringLiteral("array:string:%1").arg(fileUrl(path)),
                             QStringLiteral("string:")});
    return process.waitForFinished(kAnswerMs) && process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0;
}

} // namespace

void showInFolder(const QString &path)
{
    const QFileInfo info(path);
    if (info.exists() && showItem(info.absoluteFilePath()))
        return;
    if (info.absoluteDir().exists())
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

} // namespace mirantepages::platform
