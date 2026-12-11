// Tests workspaceKey(): plain ids and the empty id are kept, others become
// "h-" and 16 hexadecimal digits of their SHA-1, the same names
// ProfileManager gave workspace folders before the rule moved to mp_core.
// See docs/plans/m8-plugins-network.md#headers.
#include "core/WorkspaceKey.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QTest>

using namespace mirantepages;

namespace {

// workspaceFolder() of src/web/ProfileManager.cpp at commit f5e44da, as it
// was, so the moved rule is compared with the code it replaced.
bool oldIsPlainName(const QString &s)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9_-]+$"));
    return plain.match(s).hasMatch();
}

QString oldWorkspaceFolder(const QString &id)
{
    if (id.isEmpty() || oldIsPlainName(id))
        return id;
    const QByteArray hash = QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QStringLiteral("h-") + QString::fromLatin1(hash.left(16));
}

} // namespace

class TestWorkspaceKey : public QObject {
    Q_OBJECT

private slots:
    void plainIdsKept_data()
    {
        QTest::addColumn<QString>("id");
        QTest::newRow("letters") << QStringLiteral("work");
        QTest::newRow("mixed") << QStringLiteral("A-b_9");
        QTest::newRow("uuid") << QStringLiteral("3f2a1c4e-0b7d-4e8f-9a21-5c6d7e8f9a0b");
        QTest::newRow("digits") << QStringLiteral("123");
    }

    void plainIdsKept()
    {
        QFETCH(QString, id);
        QCOMPARE(workspaceKey(id), id);
        QVERIFY(isPlainName(id));
    }

    void emptyKept()
    {
        QCOMPARE(workspaceKey(QString()), QString());
        QVERIFY(!isPlainName(QString()));
    }

    // SHA-1 digits taken with shasum, apart from Qt.
    void othersHashed_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("key");
        QTest::newRow("slash") << QStringLiteral("a/b") << QStringLiteral("h-3ec69c85a4ff9683");
        QTest::newRow("dots") << QStringLiteral("../x") << QStringLiteral("h-72e4d01dd8ef43d8");
        QTest::newRow("space") << QStringLiteral("with space") << QStringLiteral("h-1ccda7ff1038be23");
        QTest::newRow("utf-8") << QString::fromUtf8("\xC3\x9Cn\xC3\xAF" "code") << QStringLiteral("h-e5ac741e1ec5e454");
    }

    void othersHashed()
    {
        QFETCH(QString, id);
        QFETCH(QString, key);
        QCOMPARE(workspaceKey(id), key);
        QVERIFY(!isPlainName(id));
        static const QRegularExpression shape(QRegularExpression::anchoredPattern(QStringLiteral("h-[0-9a-f]{16}")));
        QVERIFY(shape.match(workspaceKey(id)).hasMatch());
    }

    // The same value ProfileManager gave before, for every kind of id.
    void sameAsProfileManagerBefore_data()
    {
        QTest::addColumn<QString>("id");
        QTest::newRow("empty") << QString();
        QTest::newRow("plain") << QStringLiteral("work-1");
        QTest::newRow("slash") << QStringLiteral("a/b");
        QTest::newRow("backslash") << QStringLiteral("a\\b");
        QTest::newRow("dots") << QStringLiteral("..");
        QTest::newRow("dot") << QStringLiteral("a.b");
        QTest::newRow("utf-8") << QString::fromUtf8("\xC3\x9Cn\xC3\xAF" "code");
        QTest::newRow("long") << QString(300, QLatin1Char('/'));
    }

    void sameAsProfileManagerBefore()
    {
        QFETCH(QString, id);
        QCOMPARE(workspaceKey(id), oldWorkspaceFolder(id));
    }

    // The one change from before: "$" of the old pattern also matched before
    // a final newline, so such an id counted as plain and kept its newline.
    void finalNewlineHashed()
    {
        const QString id = QStringLiteral("abc\n");
        QVERIFY(!isPlainName(id));
        QVERIFY(workspaceKey(id).startsWith(QStringLiteral("h-")));
        QCOMPARE(oldWorkspaceFolder(id), id);
    }
};

QTEST_GUILESS_MAIN(TestWorkspaceKey)
#include "tst_workspace_key.moc"
