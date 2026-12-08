// Tests OpenedAddresses: the web addresses kept from the command line, the
// wait for a handler and for open dialogs, the order kept, addresses that
// come while the handler runs, and the file open events of macOS.
#include "ui/OpenedAddresses.h"

#include <QCoreApplication>
#include <QFileOpenEvent>
#include <QTest>

using namespace mirantepages;

namespace {

QUrl url(const char *text)
{
    return QUrl(QString::fromLatin1(text));
}

} // namespace

class TestOpenedAddresses : public QObject {
    Q_OBJECT

private slots:
    void webAddressesFromArguments()
    {
        const QList<QUrl> urls = OpenedAddresses::webAddresses(
            {QStringLiteral("https://example.org/a?b=1#c"), QStringLiteral("--hidden"), QStringLiteral("notes.md"),
             QStringLiteral("https://example.org/a b|c"),
             QStringLiteral("ftp://files.example.org/x"), QStringLiteral("HTTP://Example.com/"),
             QStringLiteral("http://"), QStringLiteral("mailto:someone@example.org")});
        // A link with characters that should be encoded is kept.
        QCOMPARE(urls, (QList<QUrl>{url("https://example.org/a?b=1#c"), url("https://example.org/a b|c"),
                                    url("HTTP://Example.com/")}));
    }

    void waitsForAHandler()
    {
        OpenedAddresses opened;
        opened.setBusy([] { return false; });
        opened.add({url("https://example.org/1"), url("file:///tmp/x.html")});
        QTest::qWait(20);
        QCOMPARE(opened.pending(), QList<QUrl>{url("https://example.org/1")});

        QList<QList<QUrl>> calls;
        opened.setHandler([&calls](const QList<QUrl> &urls) { calls << urls; });
        // Called from the event loop, not at once.
        QVERIFY(calls.isEmpty());
        QTRY_COMPARE(calls.size(), 1);
        QCOMPARE(calls.at(0), QList<QUrl>{url("https://example.org/1")});
        QVERIFY(opened.pending().isEmpty());

        // Addresses added together go in one call, in order.
        opened.add({url("https://example.org/2")});
        opened.add({url("http://example.org/3")});
        QTRY_COMPARE(calls.size(), 2);
        QCOMPARE(calls.at(1), (QList<QUrl>{url("https://example.org/2"), url("http://example.org/3")}));

        // No web address, no call.
        opened.add({url("ftp://files.example.org/x")});
        QTest::qWait(20);
        QCOMPARE(calls.size(), 2);
    }

    void waitsWhileBusy()
    {
        OpenedAddresses opened;
        bool busy = true;
        opened.setBusy([&busy] { return busy; });
        QList<QList<QUrl>> calls;
        opened.setHandler([&calls](const QList<QUrl> &urls) { calls << urls; });
        opened.add({url("https://example.org/1")});
        QTest::qWait(400);
        QVERIFY(calls.isEmpty());
        busy = false;
        QTRY_COMPARE(calls.size(), 1);
    }

    void addressesDuringTheHandlerComeLater()
    {
        OpenedAddresses opened;
        opened.setBusy([] { return false; });
        QList<QList<QUrl>> calls;
        qsizetype callsDuringTheFirst = -1;
        opened.setHandler([&calls, &opened, &callsDuringTheFirst](const QList<QUrl> &urls) {
            calls << urls;
            if (calls.size() == 1) {
                // As while the picker's own event loop runs.
                opened.add({url("https://example.org/2")});
                QTest::qWait(20);
                callsDuringTheFirst = calls.size();
            }
        });
        opened.add({url("https://example.org/1")});
        QTRY_COMPARE(calls.size(), 2);
        QCOMPARE(callsDuringTheFirst, 1);
        QCOMPARE(calls.at(1), QList<QUrl>{url("https://example.org/2")});
    }

    void fileOpenEvents()
    {
        OpenedAddresses opened;
        opened.setBusy([] { return false; });
        QList<QList<QUrl>> calls;
        opened.setHandler([&calls](const QList<QUrl> &urls) { calls << urls; });
        QCoreApplication::instance()->installEventFilter(&opened);

        QFileOpenEvent link(url("https://example.org/link"));
        QVERIFY(QCoreApplication::sendEvent(QCoreApplication::instance(), &link));
        QTRY_COMPARE(calls.size(), 1);
        QCOMPARE(calls.at(0), QList<QUrl>{url("https://example.org/link")});

        // A file is left to the application.
        QFileOpenEvent file(QStringLiteral("/tmp/notes.md"));
        QCoreApplication::sendEvent(QCoreApplication::instance(), &file);
        QTest::qWait(20);
        QCOMPARE(calls.size(), 1);
        QVERIFY(opened.pending().isEmpty());
    }
};

QTEST_MAIN(TestOpenedAddresses)
#include "tst_opened_addresses.moc"
