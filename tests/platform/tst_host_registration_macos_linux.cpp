// Tests what HostRegistration does on macOS and Linux only: no registry key,
// and an error when the manifest folder cannot be made. The rest is in
// tst_host_registration.cpp.
#include "platform/base/HostRegistration.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;
using platform::HostRegistration;

class TestHostRegistrationMacosLinux : public QObject {
    Q_OBJECT
private slots:
    void noRegistryKey()
    {
        HostRegistration registration(QStringLiteral("com.rrgmc.mirantepages"),
                                       QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg"), QStringLiteral("/host"));
        QVERIFY(registration.registryKey().isEmpty());
        // A key set is ignored too.
        registration.setRegistryKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\x"));
        QVERIFY(registration.registryKey().isEmpty());
    }

    void folderCannotBeMade()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString host = dir.filePath(QStringLiteral("mirantepages-host"));
        const QString folder = dir.filePath(QStringLiteral("hosts"));
        QFile hostFile(host);
        QVERIFY(hostFile.open(QIODevice::WriteOnly) && hostFile.write("host") == 4);
        hostFile.close();
        // A file where the folder should be.
        QFile file(folder);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("file") == 4);
        file.close();

        HostRegistration registration(QStringLiteral("com.rrgmc.mirantepages"),
                                      QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg"), host);
        registration.setManifestFolder(folder);
        QString error;
        QVERIFY(!registration.registerHost(&error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestHostRegistrationMacosLinux)
#include "tst_host_registration_macos_linux.moc"
