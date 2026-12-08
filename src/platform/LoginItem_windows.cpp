// Adapted from mirante-core src/platform/LoginItem.cpp, its Windows part:
// the per-user Run key.
#include "platform/LoginItem.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace mirantepages::platform::loginitem {

namespace {

const QString runKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const QString valueName = QStringLiteral("Mirante Pages");

} // namespace

bool isEnabled() { return QSettings(runKey, QSettings::NativeFormat).contains(valueName); }

bool setEnabled(bool enabled, QString *error)
{
    QSettings run(runKey, QSettings::NativeFormat);
    if (enabled) {
        const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        run.setValue(valueName, QStringLiteral("\"%1\" --hidden").arg(exe));
    } else {
        run.remove(valueName);
    }
    run.sync();
    if (run.status() != QSettings::NoError) {
        *error = QCoreApplication::translate("LoginItem", "The registry could not be written.");
        return false;
    }
    return true;
}

} // namespace mirantepages::platform::loginitem
