#include "platform/ShowInFolder.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

namespace mirantepages::platform {

namespace {

// The file's address, with its commas escaped too, since dbus-send splits an
// array's items at commas.
QString fileUrl(const QString &path)
{
    return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded).replace(QLatin1Char(','), QLatin1String("%2C"));
}

void openFolder(const QFileInfo &info)
{
    if (info.absoluteDir().exists())
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

} // namespace

void showInFolder(const QString &path)
{
    const QFileInfo info(path);
    const QString dbusSend = QStandardPaths::findExecutable(QStringLiteral("dbus-send"));
    if (!info.exists() || dbusSend.isEmpty()) {
        openFolder(info);
        return;
    }
    // Asks the file manager through org.freedesktop.FileManager1.ShowItems,
    // with dbus-send, so the app does not need Qt D-Bus. It runs on its own,
    // since D-Bus may first have to start the file manager; the folder opens
    // only when no file manager answers.
    auto *process = new QProcess(QCoreApplication::instance());
    QObject::connect(process, &QProcess::finished, process, [process, info](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code != 0)
            openFolder(info);
        process->deleteLater();
    });
    QObject::connect(process, &QProcess::errorOccurred, process, [process, info](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;   // finished follows
        openFolder(info);
        process->deleteLater();
    });
    process->start(dbusSend, {QStringLiteral("--session"), QStringLiteral("--print-reply"),
                              QStringLiteral("--dest=org.freedesktop.FileManager1"),
                              QStringLiteral("--type=method_call"), QStringLiteral("/org/freedesktop/FileManager1"),
                              QStringLiteral("org.freedesktop.FileManager1.ShowItems"),
                              QStringLiteral("array:string:%1").arg(fileUrl(info.absoluteFilePath())),
                              QStringLiteral("string:")});
}

} // namespace mirantepages::platform
