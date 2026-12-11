#include "platform/WorkingFolder.h"

#include <QCoreApplication>
#include <QDir>

namespace mirantepages::platform {

void moveToAppFolder()
{
    if (!QDir::setCurrent(QCoreApplication::applicationDirPath()))
        qWarning("Cannot make %ls the working folder", qUtf16Printable(QCoreApplication::applicationDirPath()));
}

} // namespace mirantepages::platform
