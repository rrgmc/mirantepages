// Tests PluginSecrets on FakeSecretStore, so no test touches the system's
// key store, with DeviceSettings on a temporary INI file: round trips,
// keys per workspace, plugin and settings file, the name and size checks,
// the limit of names, the names index, an unavailable store, Forget
// Secrets, the one queue of jobs, owners that go away, and changed(). See
// docs/plans/m8-plugins-network.md#pluginsecrets.
#include "web/PluginSecrets.h"

#include "core/DeviceSettings.h"
#include "core/WorkspaceKey.h"
#include "../support/FakeSecretStore.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QFile>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <optional>

using namespace mirantepages;

namespace {

const QString kWs = QStringLiteral("work");
const QString kPlugin = QStringLiteral("com.example.later");
const QString kOther = QStringLiteral("com.example.other");
const QString kPageUnavailable = QStringLiteral("The system's key store cannot be used here.");
const QString kForgetUnavailable =
    QStringLiteral("The system's key store cannot be used now. Nothing more was forgotten.");

// FakeSecretStore that also logs each call and counts the calls not yet
// answered, to show that jobs run one at a time and in order.
class RecordingStore : public FakeSecretStore {
public:
    QStringList log;   // "read <key>", "write <key>", "remove <key>"
    int pending = 0;
    int maxPending = 0;

    void read(const QString &key, Done done) override
    {
        begin(QStringLiteral("read"), key);
        FakeSecretStore::read(key, wrap(std::move(done)));
    }
    void write(const QString &key, const QString &value, Done done) override
    {
        begin(QStringLiteral("write"), key);
        FakeSecretStore::write(key, value, wrap(std::move(done)));
    }
    void remove(const QString &key, Done done) override
    {
        begin(QStringLiteral("remove"), key);
        FakeSecretStore::remove(key, wrap(std::move(done)));
    }

private:
    void begin(const QString &op, const QString &key)
    {
        log.append(op + QLatin1Char(' ') + key);
        maxPending = std::max(maxPending, ++pending);
    }
    Done wrap(Done done)
    {
        return [this, done = std::move(done)](const Result &result) {
            --pending;
            if (done)
                done(result);
        };
    }
};

// QTest::qWaitFor runs one pass of the event loop, then sleeps 10 ms;
// on Windows each sleep lasts 15.6 ms or more. Every answer here comes
// through a posted event, so a job takes a few passes, and 34 jobs could
// outlast 5 seconds on a slow runner. This runs the same passes and checks
// predicate after each, without sleeping.
template<typename Predicate>
bool waitFor(Predicate predicate, int timeout = 5000)
{
    if (predicate())
        return true;
    const QDeadlineTimer deadline(timeout);
    do {
        QCoreApplication::processEvents(QEventLoop::AllEvents);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (predicate())
            return true;
    } while (!deadline.hasExpired());
    return predicate();
}

void expectWarning()
{
    // The store's detail goes to the log.
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("key store.*FakeSecretStore is unavailable")));
}

} // namespace

class TestPluginSecrets : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<RecordingStore> store;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<PluginSecrets> secrets;
    bool answeredEarly = false;

    QString iniPath() const { return dir->filePath(QStringLiteral("settings.ini")); }

    QString key(const QString &ws, const QString &plugin, const QString &name) const
    {
        return settings->pluginSecretsId() + QLatin1Char('/') + workspaceKey(ws) + QLatin1Char('/') + plugin
               + QLatin1Char('/') + name;
    }

    QStringList names(const QString &ws = kWs, const QString &plugin = kPlugin) const
    {
        return settings->pluginSecretNames(workspaceKey(ws), plugin);
    }

    // Runs one call to its answer, and notes an answer that came before the
    // call returned.
    template<typename Answer, typename Start>
    std::optional<Answer> run(Start start)
    {
        auto got = std::make_shared<std::optional<Answer>>();
        auto returned = std::make_shared<bool>(false);
        start([this, got, returned](const Answer &answer) {
            if (!*returned)
                answeredEarly = true;
            *got = answer;
        });
        *returned = true;
        (void)waitFor([got] { return got->has_value(); });
        return *got;
    }

    SecretAnswer get(const QString &ws, const QString &plugin, const QString &name, PluginSecrets *with = nullptr)
    {
        PluginSecrets *s = with ? with : secrets.get();
        return run<SecretAnswer>([&](auto done) { s->get(ws, plugin, name, nullptr, done); }).value_or(timedOut());
    }
    SecretAnswer set(const QString &ws, const QString &plugin, const QString &name, const QString &value,
                     PluginSecrets *with = nullptr)
    {
        PluginSecrets *s = with ? with : secrets.get();
        return run<SecretAnswer>([&](auto done) { s->set(ws, plugin, name, value, nullptr, done); })
            .value_or(timedOut());
    }
    SecretAnswer remove(const QString &ws, const QString &plugin, const QString &name)
    {
        return run<SecretAnswer>([&](auto done) { secrets->remove(ws, plugin, name, nullptr, done); })
            .value_or(timedOut());
    }
    QString forget(const QString &plugin)
    {
        return run<QString>([&](auto done) { secrets->forget(plugin, nullptr, done); })
            .value_or(QStringLiteral("timed out"));
    }

    static SecretAnswer timedOut()
    {
        SecretAnswer answer;
        answer.code = QStringLiteral("timed out");
        return answer;
    }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
        store = std::make_unique<RecordingStore>();
        settings = std::make_unique<DeviceSettings>(iniPath());
        secrets = std::make_unique<PluginSecrets>(*store, *settings);
        answeredEarly = false;
    }

    void cleanup()
    {
        QVERIFY2(!answeredEarly, "a callback ran before its call returned");
        secrets.reset();
        // The fake's answers still queued hold the store.
        QTest::qWait(10);
        settings.reset();
        store.reset();
        dir.reset();
    }

    void workspace()
    {
        QVERIFY(secrets->workspace().isEmpty());
        secrets->setWorkspace(kWs);
        QCOMPARE(secrets->workspace(), kWs);
        secrets->setWorkspace(QString());
        QVERIFY(secrets->workspace().isEmpty());
    }

    void setGetRemove()
    {
        SecretAnswer answer = set(kWs, kPlugin, QStringLiteral("token"), QStringLiteral("abc"));
        QVERIFY2(answer.code.isEmpty(), qPrintable(answer.code));
        QVERIFY(!answer.value);
        QCOMPARE(store->values.value(key(kWs, kPlugin, QStringLiteral("token"))), QStringLiteral("abc"));
        QCOMPARE(names(), QStringList{QStringLiteral("token")});
        QVERIFY(secrets->hasSecrets(kPlugin));
        QCOMPARE(secrets->pluginsWithSecrets(), QStringList{kPlugin});

        answer = get(kWs, kPlugin, QStringLiteral("token"));
        QVERIFY(answer.code.isEmpty());
        QCOMPARE(answer.value, std::optional<QString>(QStringLiteral("abc")));

        // A new value replaces the old one.
        QVERIFY(set(kWs, kPlugin, QStringLiteral("token"), QStringLiteral("def")).code.isEmpty());
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("token")).value, std::optional<QString>(QStringLiteral("def")));
        // An empty string is a value, not none.
        QVERIFY(set(kWs, kPlugin, QStringLiteral("token"), QString()).code.isEmpty());
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("token")).value, std::optional<QString>(QString()));

        answer = remove(kWs, kPlugin, QStringLiteral("token"));
        QVERIFY(answer.code.isEmpty());
        QVERIFY(store->values.isEmpty());
        QVERIFY(names().isEmpty());
        QVERIFY(!secrets->hasSecrets(kPlugin));
        QVERIFY(secrets->pluginsWithSecrets().isEmpty());
        QVERIFY(!get(kWs, kPlugin, QStringLiteral("token")).value);
    }

    // Names that differ only in case are one name, as Windows' Credential
    // Manager would make them: the index and the key hold the lower case.
    void namesIgnoreCase()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("Token"), QStringLiteral("abc")).code.isEmpty());
        QCOMPARE(names(), QStringList{QStringLiteral("token")});
        QCOMPARE(store->values.keys(), QStringList{key(kWs, kPlugin, QStringLiteral("token"))});
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("token")).value, std::optional<QString>(QStringLiteral("abc")));
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("TOKEN")).value, std::optional<QString>(QStringLiteral("abc")));

        // Another spelling replaces the value and adds no second name.
        QVERIFY(set(kWs, kPlugin, QStringLiteral("tOKen"), QStringLiteral("def")).code.isEmpty());
        QCOMPARE(names(), QStringList{QStringLiteral("token")});
        QCOMPARE(store->values.size(), 1);
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("Token")).value, std::optional<QString>(QStringLiteral("def")));

        QVERIFY(remove(kWs, kPlugin, QStringLiteral("TOKEN")).code.isEmpty());
        QVERIFY(names().isEmpty());
        QVERIFY(store->values.isEmpty());
    }

    // Spellings of one name count once toward the 32.
    void countIgnoresCase()
    {
        for (int i = 0; i < PluginSecrets::kMaxNames; ++i)
            QVERIFY(set(kWs, kPlugin, QStringLiteral("n%1").arg(i), QStringLiteral("v")).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("N5"), QStringLiteral("new")).code.isEmpty());
        QCOMPARE(names().size(), 32);
        QCOMPARE(set(kWs, kPlugin, QStringLiteral("N32"), QStringLiteral("v")).code, QStringLiteral("tooLarge"));
        QCOMPARE(names().size(), 32);
    }

    // The key is "<secrets id>/<workspace key>/<plugin id>/<name>".
    void keyShape()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("token"), QStringLiteral("abc")).code.isEmpty());
        const QString expected =
            settings->pluginSecretsId() + QStringLiteral("/work/com.example.later/token");
        QCOMPARE(store->values.keys(), QStringList{expected});
    }

    void getMissingGivesNone()
    {
        const SecretAnswer answer = get(kWs, kPlugin, QStringLiteral("missing"));
        QVERIFY(answer.code.isEmpty());
        QVERIFY(!answer.value);
        QVERIFY(names().isEmpty());
        QCOMPARE(store->calls, 1);
    }

    // A value missing from the store counts as removed.
    void removeMissingIsDone()
    {
        QSignalSpy changed(secrets.get(), &PluginSecrets::changed);
        const SecretAnswer answer = remove(kWs, kPlugin, QStringLiteral("missing"));
        QVERIFY(answer.code.isEmpty());
        QCOMPARE(changed.count(), 0);

        // A name in the index whose value is gone leaves the index.
        settings->setPluginSecretNames(kWs, kPlugin, {QStringLiteral("lost")});
        QVERIFY(remove(kWs, kPlugin, QStringLiteral("lost")).code.isEmpty());
        QVERIFY(names().isEmpty());
        QCOMPARE(changed.count(), 1);
    }

    void workspacesAndPluginsKeptApart()
    {
        const QString ws2 = QStringLiteral("home");
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1")).code.isEmpty());
        QVERIFY(set(ws2, kPlugin, QStringLiteral("a"), QStringLiteral("2")).code.isEmpty());
        QVERIFY(set(kWs, kOther, QStringLiteral("a"), QStringLiteral("3")).code.isEmpty());

        QCOMPARE(get(kWs, kPlugin, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("1")));
        QCOMPARE(get(ws2, kPlugin, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("2")));
        QCOMPARE(get(kWs, kOther, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("3")));
        QVERIFY(!get(ws2, kOther, QStringLiteral("a")).value);
        QCOMPARE(store->values.size(), 3);

        QVERIFY(remove(ws2, kPlugin, QStringLiteral("a")).code.isEmpty());
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("1")));
        QCOMPARE(get(kWs, kOther, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("3")));
        QVERIFY(names(ws2).isEmpty());
        QCOMPARE(names(kWs, kPlugin), QStringList{QStringLiteral("a")});
        QCOMPARE(names(kWs, kOther), QStringList{QStringLiteral("a")});
    }

    // A workspace id is synced data and may hold "/": it becomes a hashed
    // key, in the store's key and in the settings key alike.
    void workspaceWithSlashIsHashed()
    {
        const QString ws = QStringLiteral("a/b");
        QVERIFY(set(ws, kPlugin, QStringLiteral("token"), QStringLiteral("abc")).code.isEmpty());
        const QString wsKey = QStringLiteral("h-3ec69c85a4ff9683");
        QCOMPARE(workspaceKey(ws), wsKey);
        const QString expected = settings->pluginSecretsId() + QLatin1Char('/') + wsKey + QStringLiteral("/")
                                 + kPlugin + QStringLiteral("/token");
        QCOMPARE(store->values.keys(), QStringList{expected});
        QCOMPARE(expected.count(QLatin1Char('/')), 3);
        QCOMPARE(settings->pluginSecretNames(wsKey, kPlugin), QStringList{QStringLiteral("token")});
        QCOMPARE(settings->pluginSecretWorkspaces(kPlugin), QStringList{wsKey});
        QCOMPARE(get(ws, kPlugin, QStringLiteral("token")).value, std::optional<QString>(QStringLiteral("abc")));
    }

    // Two settings files on one key store, as a second instance with
    // --settings would be, each have their own secrets.
    void twoSettingsFilesApart()
    {
        DeviceSettings settings2(dir->filePath(QStringLiteral("other.ini")));
        PluginSecrets secrets2(*store, settings2);
        QVERIFY(settings2.pluginSecretsId() != settings->pluginSecretsId());

        QVERIFY(set(kWs, kPlugin, QStringLiteral("token"), QStringLiteral("first")).code.isEmpty());
        QVERIFY(!get(kWs, kPlugin, QStringLiteral("token"), &secrets2).value);
        QVERIFY(!secrets2.hasSecrets(kPlugin));

        QVERIFY(set(kWs, kPlugin, QStringLiteral("token"), QStringLiteral("second"), &secrets2).code.isEmpty());
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("token")).value, std::optional<QString>(QStringLiteral("first")));
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("token"), &secrets2).value,
                 std::optional<QString>(QStringLiteral("second")));
        QCOMPARE(store->values.size(), 2);
    }

    void nameRules_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("valid");
        QTest::newRow("letter") << QStringLiteral("a") << true;
        QTest::newRow("every kind") << QStringLiteral("A.b-c_9") << true;
        QTest::newRow("64") << QString(64, QLatin1Char('x')) << true;
        QTest::newRow("dots") << QStringLiteral("..") << true;
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("65") << QString(65, QLatin1Char('x')) << false;
        QTest::newRow("slash") << QStringLiteral("a/b") << false;
        QTest::newRow("space") << QStringLiteral("a b") << false;
        QTest::newRow("non-ASCII") << QString::fromUtf8("caf\xC3\xA9") << false;
        QTest::newRow("final newline") << QStringLiteral("token\n") << false;
        QTest::newRow("colon") << QStringLiteral("a:b") << false;
    }

    void nameRules()
    {
        QFETCH(QString, name);
        QFETCH(bool, valid);
        const QString code = valid ? QString() : QStringLiteral("badRequest");

        SecretAnswer answer = set(kWs, kPlugin, name, QStringLiteral("v"));
        QCOMPARE(answer.code, code);
        if (!valid)
            QVERIFY(!answer.message.isEmpty());
        QCOMPARE(get(kWs, kPlugin, name).code, code);
        QCOMPARE(remove(kWs, kPlugin, name).code, code);
        // A refused call never reaches the store or the index.
        QCOMPARE(store->calls, valid ? 3 : 0);
        QVERIFY(names().isEmpty());
    }

    void valueSize_data()
    {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("code");
        const QString e = QString::fromUtf8("\xC3\xA9");       // two bytes
        const QString euro = QString::fromUtf8("\xE2\x82\xAC");   // three bytes
        QTest::newRow("16384 ASCII") << QString(16384, QLatin1Char('a')) << QString();
        QTest::newRow("16385 ASCII") << QString(16385, QLatin1Char('a')) << QStringLiteral("tooLarge");
        QTest::newRow("16384 bytes of 2") << e.repeated(8192) << QString();
        QTest::newRow("16385 bytes of 2") << e.repeated(8192) + QLatin1Char('a') << QStringLiteral("tooLarge");
        QTest::newRow("16383 bytes of 3, and 1") << euro.repeated(5461) + QLatin1Char('a') << QString();
        QTest::newRow("16386 bytes of 3") << euro.repeated(5462) << QStringLiteral("tooLarge");
        // Fewer characters than the limit, but more bytes.
        QTest::newRow("16384 characters of 2 bytes") << e.repeated(16384) << QStringLiteral("tooLarge");
    }

    void valueSize()
    {
        QFETCH(QString, value);
        QFETCH(QString, code);
        const SecretAnswer answer = set(kWs, kPlugin, QStringLiteral("big"), value);
        QCOMPARE(answer.code, code);
        if (code.isEmpty()) {
            QCOMPARE(get(kWs, kPlugin, QStringLiteral("big")).value, std::optional<QString>(value));
        } else {
            QVERIFY(!answer.message.isEmpty());
            QCOMPARE(store->calls, 0);
            QVERIFY(names().isEmpty());
        }
    }

    // 32 names are kept; a 33rd new one is refused, while an existing one
    // may still be set, and another workspace has its own 32.
    void atMost32Names()
    {
        for (int i = 0; i < PluginSecrets::kMaxNames; ++i)
            QVERIFY(set(kWs, kPlugin, QStringLiteral("n%1").arg(i), QStringLiteral("v")).code.isEmpty());
        QCOMPARE(names().size(), 32);

        const int calls = store->calls;
        const SecretAnswer refused = set(kWs, kPlugin, QStringLiteral("n32"), QStringLiteral("v"));
        QCOMPARE(refused.code, QStringLiteral("tooLarge"));
        QVERIFY(!refused.message.isEmpty());
        QCOMPARE(store->calls, calls);
        QCOMPARE(names().size(), 32);
        QVERIFY(!names().contains(QStringLiteral("n32")));
        QCOMPARE(store->values.size(), 32);

        QVERIFY(set(kWs, kPlugin, QStringLiteral("n5"), QStringLiteral("new")).code.isEmpty());
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("n5")).value, std::optional<QString>(QStringLiteral("new")));
        QCOMPARE(names().size(), 32);

        QVERIFY(set(QStringLiteral("home"), kPlugin, QStringLiteral("n32"), QStringLiteral("v")).code.isEmpty());
        QVERIFY(set(kWs, kOther, QStringLiteral("n32"), QStringLiteral("v")).code.isEmpty());

        // Once one is removed, a new one fits again.
        QVERIFY(remove(kWs, kPlugin, QStringLiteral("n0")).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("n32"), QStringLiteral("v")).code.isEmpty());
        QCOMPARE(names().size(), 32);
    }

    // The limit holds for calls made at once, before any has run.
    void atMost32NamesAtOnce()
    {
        QList<QString> codes;
        for (int i = 0; i < 34; ++i) {
            secrets->set(kWs, kPlugin, QStringLiteral("n%1").arg(i), QStringLiteral("v"), nullptr,
                         [&codes](const SecretAnswer &answer) { codes.append(answer.code); });
        }
        QVERIFY(waitFor([&codes] { return codes.size() == 34; }));
        QCOMPARE(codes.count(QString()), 32);
        QCOMPARE(codes.mid(32), (QList<QString>{QStringLiteral("tooLarge"), QStringLiteral("tooLarge")}));
        QCOMPARE(names().size(), 32);
    }

    void emptyWorkspace()
    {
        for (const SecretAnswer &answer : {get(QString(), kPlugin, QStringLiteral("a")),
                                           set(QString(), kPlugin, QStringLiteral("a"), QStringLiteral("v")),
                                           remove(QString(), kPlugin, QStringLiteral("a"))}) {
            QCOMPARE(answer.code, QStringLiteral("unavailable"));
            QCOMPARE(answer.message, QStringLiteral("No workspace is open."));
        }
        // The empty workspace is checked before the name.
        QCOMPARE(set(QString(), kPlugin, QStringLiteral("bad name"), QStringLiteral("v")).code,
                 QStringLiteral("unavailable"));
        QCOMPARE(store->calls, 0);
        QVERIFY(secrets->pluginsWithSecrets().isEmpty());
    }

    // Names in the order first set, and never a value in the settings file.
    void indexHoldsNamesInOrder()
    {
        const QString value = QStringLiteral("value-that-must-not-be-in-settings");
        for (const QString &name : {QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("b")})
            QVERIFY(set(kWs, kPlugin, name, value).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), value).code.isEmpty());
        QCOMPARE(names(), (QStringList{QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("b")}));

        // Closing the settings writes the file.
        secrets.reset();
        settings.reset();
        QFile file(iniPath());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        QVERIFY(text.contains("secretNames"));
        QVERIFY(!text.contains(value.toUtf8()));
        settings = std::make_unique<DeviceSettings>(iniPath());
        secrets = std::make_unique<PluginSecrets>(*store, *settings);
        QCOMPARE(names(), (QStringList{QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("b")}));
    }

    // The name is in the index before the value is in the store, and leaves
    // it only after the value left the store.
    void indexBeforeValue()
    {
        const QString name = QStringLiteral("token");
        secrets->set(kWs, kPlugin, name, QStringLiteral("v"), nullptr, nullptr);
        QVERIFY(waitFor([this] { return store->pending > 0; }));
        QCOMPARE(names(), QStringList{name});
        QVERIFY(waitFor([this] { return store->pending == 0; }));

        // The fake removes at once and answers later: the name is still
        // indexed while the answer is on its way.
        secrets->remove(kWs, kPlugin, name, nullptr, nullptr);
        QVERIFY(waitFor([this] { return store->pending > 0; }));
        QVERIFY(store->values.isEmpty());
        QCOMPARE(names(), QStringList{name});
        QVERIFY(waitFor([this] { return names().isEmpty(); }));
    }

    void unavailableSet()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("kept"), QStringLiteral("1")).code.isEmpty());
        store->unavailable = true;

        // A new name: added to the index, then taken out.
        expectWarning();
        SecretAnswer answer = set(kWs, kPlugin, QStringLiteral("new"), QStringLiteral("2"));
        QCOMPARE(answer.code, QStringLiteral("unavailable"));
        QCOMPARE(answer.message, kPageUnavailable);
        QCOMPARE(names(), QStringList{QStringLiteral("kept")});

        // An existing name stays.
        expectWarning();
        answer = set(kWs, kPlugin, QStringLiteral("kept"), QStringLiteral("3"));
        QCOMPARE(answer.code, QStringLiteral("unavailable"));
        QCOMPARE(names(), QStringList{QStringLiteral("kept")});

        expectWarning();
        answer = get(kWs, kPlugin, QStringLiteral("kept"));
        QCOMPARE(answer.code, QStringLiteral("unavailable"));
        QCOMPARE(answer.message, kPageUnavailable);
        QVERIFY(!answer.value);

        store->unavailable = false;
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("kept")).value, std::optional<QString>(QStringLiteral("1")));
    }

    void unavailableRemove()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1")).code.isEmpty());
        store->unavailable = true;
        QSignalSpy changed(secrets.get(), &PluginSecrets::changed);

        expectWarning();
        const SecretAnswer answer = remove(kWs, kPlugin, QStringLiteral("a"));
        QCOMPARE(answer.code, QStringLiteral("unavailable"));
        QCOMPARE(answer.message, kPageUnavailable);
        QCOMPARE(names(), QStringList{QStringLiteral("a")});
        QCOMPARE(store->values.size(), 1);
        QCOMPARE(changed.count(), 0);
    }

    // Every secret of the plugin in every workspace goes; other plugins'
    // stay.
    void forgetEverywhere()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1")).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("b"), QStringLiteral("2")).code.isEmpty());
        QVERIFY(set(QStringLiteral("a/b"), kPlugin, QStringLiteral("c"), QStringLiteral("3")).code.isEmpty());
        QVERIFY(set(kWs, kOther, QStringLiteral("a"), QStringLiteral("4")).code.isEmpty());
        QCOMPARE(secrets->pluginsWithSecrets(), (QStringList{kPlugin, kOther}));

        QSignalSpy changed(secrets.get(), &PluginSecrets::changed);
        QCOMPARE(forget(kPlugin), QString());
        QVERIFY(!secrets->hasSecrets(kPlugin));
        QVERIFY(secrets->hasSecrets(kOther));
        QCOMPARE(secrets->pluginsWithSecrets(), QStringList{kOther});
        QCOMPARE(store->values.keys(), QStringList{key(kWs, kOther, QStringLiteral("a"))});
        QVERIFY(changed.count() >= 1);

        // Nothing left to forget is done at once.
        QCOMPARE(forget(kPlugin), QString());
    }

    void forgetUnavailableKeepsNames()
    {
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1")).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("b"), QStringLiteral("2")).code.isEmpty());
        store->unavailable = true;

        expectWarning();
        QCOMPARE(forget(kPlugin), kForgetUnavailable);
        QCOMPARE(names(), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        QCOMPARE(store->values.size(), 2);
    }

    // The first Unavailable stops Forget Secrets: what was removed is out
    // of the index, the rest stay, and no later name is tried.
    void forgetStopsAtFirstUnavailable()
    {
        for (const QString &name : {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")})
            QVERIFY(set(kWs, kPlugin, name, QStringLiteral("v")).code.isEmpty());
        const int calls = store->calls;
        const auto connection =
            connect(secrets.get(), &PluginSecrets::changed, this, [this] { store->unavailable = true; });

        expectWarning();
        QCOMPARE(forget(kPlugin), kForgetUnavailable);
        disconnect(connection);
        QCOMPARE(store->calls - calls, 2);
        QCOMPARE(names(), (QStringList{QStringLiteral("b"), QStringLiteral("c")}));
        QCOMPARE(store->values.size(), 2);
        QVERIFY(secrets->hasSecrets(kPlugin));
    }

    // One job at a time across plugins, in the order asked, answers too.
    void oneJobAtATimeInOrder()
    {
        QStringList answers;
        auto note = [&answers](const QString &label) {
            return [&answers, label](const SecretAnswer &answer) {
                answers.append(label + QLatin1Char(':') + answer.code + QLatin1Char(':')
                               + answer.value.value_or(QStringLiteral("none")));
            };
        };
        const QString a = QStringLiteral("a");
        secrets->set(kWs, kPlugin, a, QStringLiteral("1"), nullptr, note(QStringLiteral("set1")));
        secrets->set(kWs, kOther, a, QStringLiteral("x"), nullptr, note(QStringLiteral("other")));
        secrets->set(kWs, kPlugin, a, QStringLiteral("2"), nullptr, note(QStringLiteral("set2")));
        secrets->get(kWs, kPlugin, a, nullptr, note(QStringLiteral("get1")));
        secrets->remove(kWs, kPlugin, a, nullptr, note(QStringLiteral("remove")));
        secrets->get(kWs, kPlugin, a, nullptr, note(QStringLiteral("get2")));
        QString forgotten = QStringLiteral("not yet");
        secrets->forget(kOther, nullptr, [&forgotten](const QString &error) { forgotten = error; });
        secrets->get(kWs, kOther, a, nullptr, note(QStringLiteral("get3")));
        QVERIFY(answers.isEmpty());

        QVERIFY(waitFor([&answers] { return answers.size() == 7; }));
        QCOMPARE(answers, (QStringList{QStringLiteral("set1::none"), QStringLiteral("other::none"),
                                       QStringLiteral("set2::none"), QStringLiteral("get1::2"),
                                       QStringLiteral("remove::none"), QStringLiteral("get2::none"),
                                       QStringLiteral("get3::none")}));
        QCOMPARE(forgotten, QString());
        QCOMPARE(store->maxPending, 1);
        const QString mine = key(kWs, kPlugin, a);
        const QString other = key(kWs, kOther, a);
        QCOMPARE(store->log,
                 (QStringList{QStringLiteral("write ") + mine, QStringLiteral("write ") + other,
                              QStringLiteral("write ") + mine, QStringLiteral("read ") + mine,
                              QStringLiteral("remove ") + mine, QStringLiteral("read ") + mine,
                              QStringLiteral("remove ") + other, QStringLiteral("read ") + other}));
    }

    // A job whose owner is gone still runs, so the index stays right; only
    // its answer is dropped. Refusals are dropped too.
    void destroyedOwnerGetsNoCallback()
    {
        bool called = false;
        auto *owner = new QObject;
        secrets->set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1"), owner,
                     [&called](const SecretAnswer &) { called = true; });
        secrets->get(kWs, kPlugin, QStringLiteral("bad name"), owner,
                     [&called](const SecretAnswer &) { called = true; });
        secrets->forget(kOther, owner, [&called](const QString &) { called = true; });
        delete owner;

        // A later call runs after them, in order.
        QCOMPARE(get(kWs, kPlugin, QStringLiteral("a")).value, std::optional<QString>(QStringLiteral("1")));
        QTest::qWait(10);
        QVERIFY(!called);
        QCOMPARE(names(), QStringList{QStringLiteral("a")});

        // Gone while its store call is under way.
        auto *later = new QObject;
        secrets->remove(kWs, kPlugin, QStringLiteral("a"), later, [&called](const SecretAnswer &) { called = true; });
        QVERIFY(waitFor([this] { return store->pending > 0; }));
        delete later;
        QVERIFY(waitFor([this] { return store->pending == 0; }));
        QTest::qWait(10);
        QVERIFY(!called);
        QVERIFY(names().isEmpty());
        QVERIFY(store->values.isEmpty());
    }

    // A PluginSecrets destroyed with jobs under way and waiting calls no
    // one back, and its store's late answers do nothing.
    void destroyedWithJobsUnderWay()
    {
        bool called = false;
        secrets->set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1"), nullptr,
                     [&called](const SecretAnswer &) { called = true; });
        secrets->set(kWs, kPlugin, QStringLiteral("b"), QStringLiteral("1"), nullptr,
                     [&called](const SecretAnswer &) { called = true; });
        QVERIFY(waitFor([this] { return store->pending > 0; }));
        // A refusal on its way.
        secrets->get(QString(), kPlugin, QStringLiteral("a"), nullptr,
                     [&called](const SecretAnswer &) { called = true; });
        secrets.reset();
        QTest::qWait(20);
        QVERIFY(!called);
        QCOMPARE(store->calls, 1);
    }

    void changedAfterIndexChanges()
    {
        QSignalSpy changed(secrets.get(), &PluginSecrets::changed);
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("1")).code.isEmpty());
        QCOMPARE(changed.count(), 1);
        // Same name, no index change.
        QVERIFY(set(kWs, kPlugin, QStringLiteral("a"), QStringLiteral("2")).code.isEmpty());
        QCOMPARE(changed.count(), 1);
        QVERIFY(get(kWs, kPlugin, QStringLiteral("a")).code.isEmpty());
        QCOMPARE(changed.count(), 1);
        // Refused calls change nothing.
        QCOMPARE(set(kWs, kPlugin, QStringLiteral("bad name"), QStringLiteral("2")).code,
                 QStringLiteral("badRequest"));
        QCOMPARE(changed.count(), 1);
        QVERIFY(remove(kWs, kPlugin, QStringLiteral("a")).code.isEmpty());
        QCOMPARE(changed.count(), 2);

        // Each change is in the index by the time changed() comes.
        QStringList seen;
        connect(secrets.get(), &PluginSecrets::changed, this,
                [this, &seen] { seen.append(names().join(QLatin1Char(','))); });
        QVERIFY(set(kWs, kPlugin, QStringLiteral("b"), QStringLiteral("1")).code.isEmpty());
        QVERIFY(set(kWs, kPlugin, QStringLiteral("c"), QStringLiteral("1")).code.isEmpty());
        QCOMPARE(forget(kPlugin), QString());
        QCOMPARE(seen, (QStringList{QStringLiteral("b"), QStringLiteral("b,c"), QStringLiteral("c"), QString()}));
    }
};

QTEST_GUILESS_MAIN(TestPluginSecrets)
#include "tst_plugin_secrets.moc"
