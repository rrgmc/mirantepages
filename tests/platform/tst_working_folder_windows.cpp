// Tests platform::moveToAppFolder() on Windows, where it makes the app's own
// folder the working folder, so Qt WebEngine does not start in System32.
#include "platform/WorkingFolder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTest>

using namespace mirantepages;

class TestWorkingFolderWindows : public QObject {
    Q_OBJECT
private slots:
    void leavesTheSystemFolder()
    {
        const QString previous = QDir::currentPath();
        QVERIFY(QDir::setCurrent(QDir::rootPath()));
        platform::moveToAppFolder();
        QCOMPARE(QFileInfo(QDir::currentPath()).canonicalFilePath(),
                 QFileInfo(QCoreApplication::applicationDirPath()).canonicalFilePath());
        QDir::setCurrent(previous);
    }
};

QTEST_MAIN(TestWorkingFolderWindows)
#include "tst_working_folder_windows.moc"
