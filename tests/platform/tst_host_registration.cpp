// Tests HostRegistration in a temporary folder: each state, register,
// unregister, a manifest for another path, a manifest without the extension,
// and a missing host. On Windows the registry key is one under
// HKEY_CURRENT_USER\Software\rrgmc-mirantepages-tests, removed after each
// test. What only some systems do is in tst_host_registration_<system>.cpp.
#include "platform/base/HostRegistration.h"

#include "../support/TestRegistry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;
using platform::HostRegistration;
using State = HostRegistration::State;

namespace {

const QString hostName = QStringLiteral("com.rrgmc.mirantepages");
const QString extensionId = QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg");
const QString origin = QStringLiteral("chrome-extension://dnhfgobemfcoaoakclcnjdgeiiilgkgg/");

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool writeJson(const QString &path, const QJsonObject &object)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(object).toJson()) > 0;
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

} // namespace

class TestHostRegistration : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;

    QString hostPath() const { return dir->filePath(QStringLiteral("app/mirantepages-host")); }
    QString folder() const { return dir->filePath(QStringLiteral("hosts")); }

    // A registration in the temporary folder, and on Windows under the
    // test key.
    std::unique_ptr<HostRegistration> make(const QString &host) const
    {
        auto registration = std::make_unique<HostRegistration>(hostName, extensionId, host);
        registration->setManifestFolder(folder());
        registration->setRegistryKey(test::testRegistryKey(hostName));
        return registration;
    }

    // Writes a manifest by hand where the registration looks for it, as
    // another copy of the app would.
    void writeOtherManifest(const HostRegistration &registration, const QJsonObject &manifest)
    {
        QVERIFY(QDir().mkpath(folder()));
        QVERIFY(writeJson(registration.manifestPath(), manifest));
        QVERIFY(test::pointRegistryKeyAt(registration.registryKey(), registration.manifestPath()));
    }

private slots:
    void init()
    {
        test::removeTestRegistryKey(hostName);
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        QVERIFY(QDir().mkpath(QFileInfo(hostPath()).path()));
        QVERIFY(writeFile(hostPath(), QByteArrayLiteral("host")));
    }

    void cleanup()
    {
        dir.reset();
        test::removeTestRegistryKey(hostName);
    }

    void paths()
    {
        const auto registration = make(hostPath());
        QCOMPARE(registration->hostName(), hostName);
        QCOMPARE(registration->hostExecutable(), hostPath());
        QCOMPARE(registration->manifestFolder(), folder());
        QCOMPARE(registration->manifestPath(), folder() + QStringLiteral("/com.rrgmc.mirantepages.json"));
    }

    void defaultFolder()
    {
        const QString folder = HostRegistration::defaultManifestFolder();
        QVERIFY(folder.endsWith(QStringLiteral("/NativeMessagingHosts")));
        // Without a folder set, the registration uses the default.
        QCOMPARE(HostRegistration(hostName, extensionId, hostPath()).manifestFolder(), folder);
    }

    void writtenManifest()
    {
        const QJsonObject written = make(hostPath())->manifest();
        QCOMPARE(written.value(QStringLiteral("name")).toString(), hostName);
        QCOMPARE(written.value(QStringLiteral("description")).toString(), QStringLiteral("Mirante Pages"));
        QCOMPARE(written.value(QStringLiteral("path")).toString(), QDir::toNativeSeparators(hostPath()));
        QCOMPARE(written.value(QStringLiteral("type")).toString(), QStringLiteral("stdio"));
        QCOMPARE(written.value(QStringLiteral("allowed_origins")).toArray(), QJsonArray{origin});
    }

    void notRegisteredAtFirst()
    {
        const auto registration = make(hostPath());
        QCOMPARE(registration->state(), State::NotRegistered);
        QVERIFY(registration->registeredPath().isEmpty());
    }

    void registerWritesTheManifest()
    {
        const auto registration = make(hostPath());
        QString error;
        QVERIFY2(registration->registerHost(&error), qPrintable(error));
        QCOMPARE(registration->state(), State::Registered);
        QCOMPARE(registration->registeredPath(), QDir::toNativeSeparators(hostPath()));
        QCOMPARE(readJson(registration->manifestPath()), registration->manifest());
        // Again is fine.
        QVERIFY(registration->registerHost(&error));
        QCOMPARE(registration->state(), State::Registered);
    }

    void unregisterRemovesIt()
    {
        const auto registration = make(hostPath());
        QVERIFY(registration->registerHost());
        QString error;
        QVERIFY2(registration->unregisterHost(&error), qPrintable(error));
        QCOMPARE(registration->state(), State::NotRegistered);
        QVERIFY(!QFileInfo::exists(registration->manifestPath()));
        // Nothing to remove is a success.
        QVERIFY(registration->unregisterHost(&error));
    }

    void otherPath()
    {
        const auto registration = make(hostPath());
        const QString other = dir->filePath(QStringLiteral("old/mirantepages-host"));
        writeOtherManifest(*registration, HostRegistration(hostName, extensionId, other).manifest());
        QCOMPARE(registration->state(), State::OtherPath);
        QCOMPARE(registration->registeredPath(), QDir::toNativeSeparators(other));

        // Registering points Chrome to this host.
        QVERIFY(registration->registerHost());
        QCOMPARE(registration->state(), State::Registered);
    }

    void withoutTheExtension()
    {
        const auto registration = make(hostPath());
        QJsonObject written = registration->manifest();
        written.insert(QStringLiteral("allowed_origins"),
                       QJsonArray{QStringLiteral("chrome-extension://abcdefghijklmnopabcdefghijklmnop/")});
        writeOtherManifest(*registration, written);
        QCOMPARE(registration->state(), State::OtherPath);
        QCOMPARE(registration->registeredPath(), QDir::toNativeSeparators(hostPath()));
    }

    void notJson()
    {
        const auto registration = make(hostPath());
        QVERIFY(QDir().mkpath(folder()));
        QVERIFY(writeFile(registration->manifestPath(), QByteArrayLiteral("not json")));
        QVERIFY(test::pointRegistryKeyAt(registration->registryKey(), registration->manifestPath()));
        QCOMPARE(registration->state(), State::OtherPath);
        QVERIFY(registration->registeredPath().isEmpty());
    }

    // The same path spelled another way still counts as this host.
    void samePathOtherSpelling()
    {
        const auto registration = make(hostPath());
        QJsonObject written = registration->manifest();
        written.insert(QStringLiteral("path"), dir->filePath(QStringLiteral("app/../app/mirantepages-host")));
        writeOtherManifest(*registration, written);
        QCOMPARE(registration->state(), State::Registered);
    }

    void missingHost()
    {
        const auto registration = make(dir->filePath(QStringLiteral("nowhere/mirantepages-host")));
        QCOMPARE(registration->state(), State::NoHost);
        QString error;
        QVERIFY(!registration->registerHost(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFileInfo::exists(registration->manifestPath()));
        // Even with a manifest, a missing host is the state.
        writeOtherManifest(*registration, registration->manifest());
        QCOMPARE(registration->state(), State::NoHost);
    }
};

QTEST_GUILESS_MAIN(TestHostRegistration)
#include "tst_host_registration.moc"
