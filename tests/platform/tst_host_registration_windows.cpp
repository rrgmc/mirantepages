// Tests what HostRegistration does on Windows only: the registry key that
// names the manifest, under HKEY_CURRENT_USER\Software\rrgmc-mirantepages-tests
// in these tests. The rest is in tst_host_registration.cpp.
#include "platform/base/HostRegistration.h"

#include "../support/TestRegistry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;
using platform::HostRegistration;
using State = HostRegistration::State;

namespace {

const QString hostName = QStringLiteral("com.rrgmc.mirantepages");
const QString extensionId = QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg");
// Another name than tst_host_registration's, so the two can run together.
const QString keyName = QStringLiteral("com.rrgmc.mirantepages.windows");

} // namespace

class TestHostRegistrationWindows : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;

    QString hostPath() const { return dir->filePath(QStringLiteral("app/mirantepages-host")); }

    std::unique_ptr<HostRegistration> make() const
    {
        auto registration = std::make_unique<HostRegistration>(hostName, extensionId, hostPath());
        registration->setManifestFolder(dir->filePath(QStringLiteral("hosts")));
        registration->setRegistryKey(test::testRegistryKey(keyName));
        return registration;
    }

private slots:
    void init()
    {
        test::removeTestRegistryKey(keyName);
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        QVERIFY(QDir().mkpath(QFileInfo(hostPath()).path()));
        QFile host(hostPath());
        QVERIFY(host.open(QIODevice::WriteOnly) && host.write("host") == 4);
    }

    void cleanup()
    {
        dir.reset();
        test::removeTestRegistryKey(keyName);
    }

    void registryKeys()
    {
        QCOMPARE(make()->registryKey(), test::testRegistryKey(keyName));
        QCOMPARE(HostRegistration(hostName, extensionId, hostPath()).registryKey(),
                 QStringLiteral("HKEY_CURRENT_USER\\Software\\Google\\Chrome\\NativeMessagingHosts\\"
                                "com.rrgmc.mirantepages"));
    }

    void registerWritesTheKey()
    {
        const auto registration = make();
        QString error;
        QVERIFY2(registration->registerHost(&error), qPrintable(error));
        const QSettings key(registration->registryKey(), QSettings::NativeFormat);
        QCOMPARE(key.value(QStringLiteral("Default")).toString(),
                 QDir::toNativeSeparators(registration->manifestPath()));
    }

    void unregisterRemovesTheKey()
    {
        const auto registration = make();
        QVERIFY(registration->registerHost());
        QString error;
        QVERIFY2(registration->unregisterHost(&error), qPrintable(error));
        // The tests' key no longer holds this test's key.
        const QString key = registration->registryKey();
        const QSettings parent(key.section(QLatin1Char('\\'), 0, -2), QSettings::NativeFormat);
        QVERIFY(!parent.childGroups().contains(keyName));
    }

    // Chrome reads the manifest the key names, wherever it is.
    void keyNamesTheManifest()
    {
        const auto registration = make();
        QVERIFY(registration->registerHost());
        QSettings key(registration->registryKey(), QSettings::NativeFormat);
        key.remove(QStringLiteral("Default"));
        key.sync();
        QCOMPARE(registration->state(), State::NotRegistered);
    }
};

QTEST_GUILESS_MAIN(TestHostRegistrationWindows)
#include "tst_host_registration_windows.moc"
