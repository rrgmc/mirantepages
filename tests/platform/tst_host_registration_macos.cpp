// Tests HostRegistration's manifest folder on macOS, where Chrome looks for it.
#include "platform/base/HostRegistration.h"

#include <QDir>
#include <QTest>

using namespace mirantepages;

class TestHostRegistrationMacos : public QObject {
    Q_OBJECT
private slots:
    void defaultFolder()
    {
        QCOMPARE(platform::HostRegistration::defaultManifestFolder(),
                 QDir::homePath() + QStringLiteral("/Library/Application Support/Google/Chrome/NativeMessagingHosts"));
    }
};

QTEST_GUILESS_MAIN(TestHostRegistrationMacos)
#include "tst_host_registration_macos.moc"
