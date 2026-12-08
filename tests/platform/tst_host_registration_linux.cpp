// Tests HostRegistration's manifest folder on Linux, under XDG_CONFIG_HOME.
#include "platform/base/HostRegistration.h"

#include <QTest>

using namespace mirantepages;

class TestHostRegistrationLinux : public QObject {
    Q_OBJECT
private slots:
    void defaultFolder()
    {
        QVERIFY(platform::HostRegistration::defaultManifestFolder().endsWith(
            QStringLiteral("/google-chrome/NativeMessagingHosts")));
    }
};

QTEST_GUILESS_MAIN(TestHostRegistrationLinux)
#include "tst_host_registration_linux.moc"
