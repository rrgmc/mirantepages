// Tests HostRegistration in a temporary folder: each state, register,
// unregister, a manifest for another path, a manifest without the extension,
// and a missing host. On Windows the registry key is one under
// HKEY_CURRENT_USER\Software\rrgmc-mirantepages-tests, removed after each
// test.
#include "platform/base/HostRegistration.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#ifdef Q_OS_WIN
#include <QSettings>
#endif

#include <memory>

using namespace mirantepages;
using platform::HostRegistration;
using State = HostRegistration::State;

namespace {

const QString hostName = QStringLiteral("com.rrgmc.mirantepages");
const QString extensionId = QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg");
const QString origin = QStringLiteral("chrome-extension://dnhfgobemfcoaoakclcnjdgeiiilgkgg/");

#ifdef Q_OS_WIN
const QString testsParentKey = QStringLiteral("HKEY_CURRENT_USER\\Software");
const QString testsKeyName = QStringLiteral("rrgmc-mirantepages-tests");
const QString testKey = testsParentKey + QLatin1Char('\\') + testsKeyName + QLatin1Char('\\') + hostName;
#endif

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
#ifdef Q_OS_WIN
        registration->setRegistryKey(testKey);
#endif
        return registration;
    }

    // Writes a manifest by hand where the registration looks for it, as
    // another copy of the app would.
    void writeOtherManifest(const HostRegistration &registration, const QJsonObject &manifest)
    {
        QVERIFY(QDir().mkpath(folder()));
        QVERIFY(writeJson(registration.manifestPath(), manifest));
#ifdef Q_OS_WIN
        QSettings key(registration.registryKey(), QSettings::NativeFormat);
        key.setValue(QStringLiteral("Default"), QDir::toNativeSeparators(registration.manifestPath()));
        key.sync();
        QCOMPARE(key.status(), QSettings::NoError);
#endif
    }

    static void removeTestKey()
    {
#ifdef Q_OS_WIN
        // This test's key, then the tests' key once no other test uses it.
        bool empty = false;
        {
            QSettings tests(testsParentKey + QLatin1Char('\\') + testsKeyName, QSettings::NativeFormat);
            tests.remove(hostName);
            tests.sync();
            empty = tests.childGroups().isEmpty() && tests.childKeys().isEmpty();
        }
        if (empty) {
            QSettings parent(testsParentKey, QSettings::NativeFormat);
            parent.remove(testsKeyName);
            parent.sync();
        }
#endif
    }

private slots:
    void init()
    {
        removeTestKey();
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        QVERIFY(QDir().mkpath(QFileInfo(hostPath()).path()));
        QVERIFY(writeFile(hostPath(), QByteArrayLiteral("host")));
    }

    void cleanup()
    {
        dir.reset();
        removeTestKey();
    }

    void paths()
    {
        const auto registration = make(hostPath());
        QCOMPARE(registration->hostName(), hostName);
        QCOMPARE(registration->hostExecutable(), hostPath());
        QCOMPARE(registration->manifestFolder(), folder());
        QCOMPARE(registration->manifestPath(), folder() + QStringLiteral("/com.rrgmc.mirantepages.json"));
#ifdef Q_OS_WIN
        QCOMPARE(registration->registryKey(), testKey);
        QCOMPARE(HostRegistration(hostName, extensionId, hostPath()).registryKey(),
                 QStringLiteral("HKEY_CURRENT_USER\\Software\\Google\\Chrome\\NativeMessagingHosts\\"
                                "com.rrgmc.mirantepages"));
#else
        QVERIFY(registration->registryKey().isEmpty());
#endif
    }

    void defaultFolder()
    {
        const QString folder = HostRegistration::defaultManifestFolder();
        QVERIFY(folder.endsWith(QStringLiteral("/NativeMessagingHosts")));
#if defined(Q_OS_MACOS)
        QCOMPARE(folder, QDir::homePath() + QStringLiteral("/Library/Application Support/Google/Chrome/"
                                                           "NativeMessagingHosts"));
#elif defined(Q_OS_LINUX)
        QVERIFY(folder.endsWith(QStringLiteral("/google-chrome/NativeMessagingHosts")));
#endif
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
#ifdef Q_OS_WIN
        const QSettings key(testKey, QSettings::NativeFormat);
        QCOMPARE(key.value(QStringLiteral("Default")).toString(),
                 QDir::toNativeSeparators(registration->manifestPath()));
#endif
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
#ifdef Q_OS_WIN
        const QSettings parent(testsParentKey + QLatin1Char('\\') + testsKeyName, QSettings::NativeFormat);
        QVERIFY(!parent.childGroups().contains(hostName));
#endif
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
#ifdef Q_OS_WIN
        QSettings key(testKey, QSettings::NativeFormat);
        key.setValue(QStringLiteral("Default"), QDir::toNativeSeparators(registration->manifestPath()));
        key.sync();
#endif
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

#ifdef Q_OS_WIN
    // On Windows, Chrome reads the manifest the key names, wherever it is.
    void keyNamesTheManifest()
    {
        const auto registration = make(hostPath());
        QVERIFY(registration->registerHost());
        QSettings key(testKey, QSettings::NativeFormat);
        key.remove(QStringLiteral("Default"));
        key.sync();
        QCOMPARE(registration->state(), State::NotRegistered);
    }
#else
    void folderCannotBeMade()
    {
        // A file where the folder should be.
        QVERIFY(writeFile(folder(), QByteArrayLiteral("file")));
        const auto registration = make(hostPath());
        QString error;
        QVERIFY(!registration->registerHost(&error));
        QVERIFY(!error.isEmpty());
    }
#endif
};

QTEST_GUILESS_MAIN(TestHostRegistration)
#include "tst_host_registration.moc"
