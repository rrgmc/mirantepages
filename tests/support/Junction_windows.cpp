#include "Junction.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>

namespace mirantepages::test {

bool makeJunction(const QString &link, const QString &target)
{
    QProcess mklink;
    mklink.start(QStringLiteral("cmd.exe"), {QStringLiteral("/c"), QStringLiteral("mklink"), QStringLiteral("/J"),
                                             QDir::toNativeSeparators(link), QDir::toNativeSeparators(target)});
    return mklink.waitForFinished(10000) && mklink.exitStatus() == QProcess::NormalExit && mklink.exitCode() == 0
           && QFileInfo(link).isJunction();
}

} // namespace mirantepages::test
