// Tests BrowserOpener: only http and https addresses open, in order, through
// the handler, and open() counts those the handler opened.
#include "bridge/BrowserOpener.h"

#include <QTest>

using namespace mirantepages;

class TestBrowserOpener : public QObject {
    Q_OBJECT
private slots:
    void actionText()
    {
        BrowserOpener opener;
        QCOMPARE(opener.actionText(), QStringLiteral("Open in Browser"));
    }

    void openableKeepsHttpAndHttpsInOrder()
    {
        const QList<QUrl> urls{
            QUrl(QStringLiteral("https://b.example/")),
            QUrl(QStringLiteral("file:///tmp/a.txt")),
            QUrl(QStringLiteral("http://a.example/page?q=1")),
            QUrl(QStringLiteral("mailto:someone@example.com")),
            QUrl(),
            QUrl(QStringLiteral("data:text/plain,hello")),
            QUrl(QStringLiteral("HTTPS://c.example/")),
            QUrl(QStringLiteral("javascript:alert(1)")),
            QUrl(QStringLiteral("about:blank")),
        };
        const QList<QUrl> expected{
            QUrl(QStringLiteral("https://b.example/")),
            QUrl(QStringLiteral("http://a.example/page?q=1")),
            QUrl(QStringLiteral("https://c.example/")),
        };
        QCOMPARE(BrowserOpener::openable(urls), expected);
        QVERIFY(BrowserOpener::openable({}).isEmpty());
    }

    void openGoesThroughTheHandlerInOrder()
    {
        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened.append(url);
            return true;
        });
        const QList<QUrl> urls{
            QUrl(QStringLiteral("https://one.example/")),
            QUrl(QStringLiteral("about:blank")),
            QUrl(QStringLiteral("http://two.example/")),
            QUrl(QStringLiteral("https://three.example/x")),
        };
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue")), 3);
        QCOMPARE(opened, (QList<QUrl>{QUrl(QStringLiteral("https://one.example/")),
                                      QUrl(QStringLiteral("http://two.example/")),
                                      QUrl(QStringLiteral("https://three.example/x"))}));
    }

    // Addresses the handler could not open are not counted, and the rest
    // still open.
    void openCountsOnlyThoseOpened()
    {
        BrowserOpener opener;
        QList<QUrl> tried;
        opener.setUrlHandler([&tried](const QUrl &url) {
            tried.append(url);
            return url.host() != QStringLiteral("fails.example");
        });
        const QList<QUrl> urls{
            QUrl(QStringLiteral("https://fails.example/")),
            QUrl(QStringLiteral("https://works.example/")),
        };
        QCOMPARE(opener.open(urls), 1);
        QCOMPARE(tried, urls);
    }

    void nothingToOpen()
    {
        BrowserOpener opener;
        int calls = 0;
        opener.setUrlHandler([&calls](const QUrl &) {
            ++calls;
            return true;
        });
        QCOMPARE(opener.open({QUrl(QStringLiteral("file:///etc/hosts"))}), 0);
        QCOMPARE(opener.open({}), 0);
        QCOMPARE(calls, 0);
    }
};

QTEST_GUILESS_MAIN(TestBrowserOpener)
#include "tst_browser_opener.moc"
