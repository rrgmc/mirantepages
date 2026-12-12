// Tests BrowserOpener: only http and https addresses open, in order, through
// the handler, and open() counts those the handler opened. The default
// browser always goes through the handler, even while the extension is
// connected. Chrome goes through a fake extension link while it is connected,
// with the tab group's name and colour, and opens nothing when it is not;
// chromeAvailable() follows the link.
#include "bridge/BrowserOpener.h"

#include "bridge/ExtensionLink.h"

#include <QTest>

using namespace mirantepages;

namespace {

// Records what BrowserOpener asks of the extension.
class FakeLink : public ExtensionLink {
public:
    bool extensionConnected() const override { return connected; }
    void openTabs(const QList<QUrl> &urls, const QString &groupName, const QString &colour) override
    {
        calls.append(Call{urls, groupName, colour});
    }

    struct Call {
        QList<QUrl> urls;
        QString groupName;
        QString colour;
    };
    bool connected = false;
    QList<Call> calls;
};

} // namespace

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

    void chromeAvailableFollowsTheExtension()
    {
        BrowserOpener opener;
        QVERIFY(!opener.chromeAvailable());
        FakeLink link;
        opener.setExtension(&link);
        QVERIFY(!opener.chromeAvailable());
        link.connected = true;
        QVERIFY(opener.chromeAvailable());
        QCOMPARE(opener.actionText(), QStringLiteral("Open in Browser"));
        QCOMPARE(opener.chromeActionText(), QStringLiteral("Open in Chrome"));
        opener.setExtension(nullptr);
        QVERIFY(!opener.chromeAvailable());
    }

    // For Chrome, while connected, the openable addresses go to the
    // extension at once, as one tab group, and the handler is not called.
    void openInChromeGoesThroughTheExtension()
    {
        BrowserOpener opener;
        FakeLink link;
        link.connected = true;
        opener.setExtension(&link);
        int handled = 0;
        opener.setUrlHandler([&handled](const QUrl &) {
            ++handled;
            return true;
        });
        const QList<QUrl> urls{
            QUrl(QStringLiteral("https://one.example/")),
            QUrl(QStringLiteral("about:blank")),
            QUrl(QStringLiteral("http://two.example/")),
        };
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue"), BrowserOpener::Target::Chrome), 2);
        QCOMPARE(opener.open({QUrl(QStringLiteral("https://single.example/"))}, {}, {}, BrowserOpener::Target::Chrome), 1);
        QCOMPARE(handled, 0);
        QCOMPARE(link.calls.size(), qsizetype(2));
        QCOMPARE(link.calls.at(0).urls, (QList<QUrl>{QUrl(QStringLiteral("https://one.example/")),
                                                     QUrl(QStringLiteral("http://two.example/"))}));
        QCOMPARE(link.calls.at(0).groupName, QStringLiteral("Work"));
        QCOMPARE(link.calls.at(0).colour, QStringLiteral("blue"));
        QCOMPARE(link.calls.at(1).urls, QList<QUrl>{QUrl(QStringLiteral("https://single.example/"))});
        QVERIFY(link.calls.at(1).groupName.isEmpty());
        QVERIFY(link.calls.at(1).colour.isEmpty());

        // Nothing openable sends nothing.
        QCOMPARE(opener.open({QUrl(QStringLiteral("file:///etc/hosts"))}, QStringLiteral("Work"), {}, BrowserOpener::Target::Chrome), 0);
        QCOMPARE(link.calls.size(), qsizetype(2));
    }

    // The default browser goes through the handler whether or not the
    // extension is connected; Chrome opens nothing while it is not.
    void defaultBrowserIgnoresTheExtension()
    {
        BrowserOpener opener;
        FakeLink link;
        opener.setExtension(&link);
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened.append(url);
            return true;
        });
        const QList<QUrl> urls{QUrl(QStringLiteral("https://one.example/")), QUrl(QStringLiteral("https://two.example/"))};
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue")), 2);
        QCOMPARE(opened, urls);
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue"), BrowserOpener::Target::Chrome), 0);
        QVERIFY(link.calls.isEmpty());

        link.connected = true;
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue")), 2);
        QCOMPARE(opened, urls + urls);
        QVERIFY(link.calls.isEmpty());
        QCOMPARE(opener.open(urls, QStringLiteral("Work"), QStringLiteral("blue"), BrowserOpener::Target::Chrome), 2);
        QCOMPARE(opened.size(), qsizetype(4));
        QCOMPARE(link.calls.size(), qsizetype(1));
    }
};

QTEST_GUILESS_MAIN(TestBrowserOpener)
#include "tst_browser_opener.moc"
