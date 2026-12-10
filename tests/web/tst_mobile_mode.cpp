// Tests MobileMode and WebPage::setMobile(): the user agent and the column
// width, the headers a page in mobile version sends to a local HTTP server
// for the page and its image, the values its JavaScript sees in the page and
// in an iframe, and the desktop values once it is switched off. Pages use a
// profile that keeps nothing.
#include "web/MobileMode.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QHash>
#include <QPointer>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>

#include <memory>

using namespace mirantepages;

namespace {

using Headers = QHash<QByteArray, QByteArray>;

// A tiny HTTP server on 127.0.0.1 that keeps the headers of the last request
// for each path. "/" is a page with an image and an iframe.
class Server : public QObject {
public:
    Server()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                socket->setParent(this);
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    bool listen() { return server.listen(QHostAddress::LocalHost); }
    QUrl url(const QString &path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path));
    }

    QHash<QString, Headers> requests;

private:
    void read(QTcpSocket *socket)
    {
        QByteArray &buffer = buffers[socket];
        buffer += socket->readAll();
        const qsizetype end = buffer.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        const QList<QByteArray> lines = buffer.left(end).split('\n');
        buffers.remove(socket);
        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        const QString path = QString::fromLatin1(first.value(1));
        Headers headers;
        for (qsizetype i = 1; i < lines.size(); ++i) {
            const QByteArray line = lines.at(i).trimmed();
            const qsizetype colon = line.indexOf(':');
            if (colon > 0)
                headers.insert(line.left(colon).toLower(), line.mid(colon + 1).trimmed());
        }
        requests.insert(path, headers);

        QByteArray type = "text/html";
        QByteArray body;
        if (path == QLatin1String("/"))
            body = "<html><body><img src='/image.svg'><iframe src='/frame'></iframe></body></html>";
        else if (path == QLatin1String("/frame"))
            body = "<html><body>frame</body></html>";
        else if (path == QLatin1String("/image.svg")) {
            type = "image/svg+xml";
            body = "<svg xmlns='http://www.w3.org/2000/svg' width='4' height='4'/>";
        }
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nCache-Control: no-store\r\n"
                      "Connection: close\r\nContent-Length: " + QByteArray::number(body.size())
                      + "\r\n\r\n" + body);
        socket->disconnectFromHost();
    }

    QTcpServer server;
    QHash<QTcpSocket *, QByteArray> buffers;
};

bool load(QWebEnginePage *page, const QUrl &url)
{
    QSignalSpy loaded(page, &QWebEnginePage::loadFinished);
    page->load(url);
    return loaded.wait(10000) && loaded.at(0).at(0).toBool();
}

bool reload(QWebEnginePage *page)
{
    QSignalSpy loaded(page, &QWebEnginePage::loadFinished);
    page->triggerAction(QWebEnginePage::ReloadAndBypassCache);
    return loaded.wait(10000) && loaded.at(0).at(0).toBool();
}

QVariant evaluate(QWebEnginePage *page, const QString &script)
{
    QVariant result;
    bool done = false;
    page->runJavaScript(script, QWebEngineScript::MainWorld, [&](const QVariant &value) {
        result = value;
        done = true;
    });
    if (!QTest::qWaitFor([&] { return done; }, 10000))
        return {};
    return result;
}

} // namespace

class TestMobileMode : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    Server server;

private slots:
    void initTestCase()
    {
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
        QVERIFY(server.listen());
    }

    void cleanupTestCase() { profile.reset(); }

    void userAgent()
    {
        QCOMPARE(mobileUserAgent(QStringLiteral("134.0.6998.208")),
                 QStringLiteral("Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) "
                                "Chrome/134.0.0.0 Mobile Safari/537.36"));
        QVERIFY(mobileUserAgent(QString()).contains(QLatin1String("Chrome/0.0.0.0")));
        const QString current = mobileUserAgent();
        QVERIFY(current.contains(QLatin1String("Android")));
        QVERIFY(!current.contains(QLatin1String("Chrome/0.")));
    }

    void columnWidth()
    {
        QCOMPARE(mobileColumnWidth(1.0), kMobileWidth);
        QCOMPARE(mobileColumnWidth(1.5), 618);
        QCOMPARE(mobileColumnWidth(0.5), 206);
        QCOMPARE(mobileColumnWidth(0), kMobileWidth);
    }

    void switching()
    {
        WebPage page(profile.get());
        QVERIFY(!page.isMobile());
        page.setMobile(true);
        QVERIFY(page.isMobile());
        QCOMPARE(page.scripts().find(QStringLiteral("mirantepages-identity")).size(), 1);
        QVERIFY(!page.settings()->testAttribute(QWebEngineSettings::ShowScrollBars));
        page.setMobile(true);
        QCOMPARE(page.scripts().find(QStringLiteral("mirantepages-identity")).size(), 1);
        page.setMobile(false);
        QVERIFY(!page.isMobile());
        QVERIFY(page.scripts().find(QStringLiteral("mirantepages-identity")).isEmpty());
        QVERIFY(page.settings()->testAttribute(QWebEngineSettings::ShowScrollBars));
    }

    void mobilePageSendsAndShowsMobileValues()
    {
        WebPage page(profile.get());
        page.setMobile(true);
        server.requests.clear();
        QVERIFY(load(&page, server.url(QStringLiteral("/"))));
        QTRY_VERIFY_WITH_TIMEOUT(server.requests.contains(QStringLiteral("/image.svg")), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(server.requests.contains(QStringLiteral("/frame")), 10000);

        const QByteArray userAgent = mobileUserAgent().toUtf8();
        for (const QString &path : {QStringLiteral("/"), QStringLiteral("/image.svg"), QStringLiteral("/frame")}) {
            const Headers headers = server.requests.value(path);
            QCOMPARE(headers.value("user-agent"), userAgent);
            QCOMPARE(headers.value("sec-ch-ua-mobile"), QByteArray("?1"));
            QCOMPARE(headers.value("sec-ch-ua-platform"), QByteArray("\"Android\""));
        }

        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgent")).toString(), mobileUserAgent());
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.platform")).toString(), QStringLiteral("Linux armv81"));
        QCOMPARE(evaluate(&page, QStringLiteral("screen.width")).toInt(), kMobileWidth);
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.mobile")).toBool(), true);
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.platform")).toString(),
                 QStringLiteral("Android"));
        QVERIFY(evaluate(&page, QStringLiteral("JSON.stringify(navigator.userAgentData)"))
                    .toString()
                    .contains(QLatin1String("\"mobile\":true")));
        QCOMPARE(evaluate(&page, QStringLiteral("document.querySelector('iframe').contentWindow.navigator.userAgent"))
                     .toString(),
                 mobileUserAgent());

        // getHighEntropyValues() answers asynchronously; keep its answer.
        evaluate(&page, QStringLiteral("navigator.userAgentData.getHighEntropyValues(['platformVersion', 'model'])"
                                       ".then(v => { window.highEntropy = JSON.stringify(v); }); 0"));
        QTRY_VERIFY_WITH_TIMEOUT(!evaluate(&page, QStringLiteral("window.highEntropy || ''")).toString().isEmpty(),
                                 10000);
        const QString highEntropy = evaluate(&page, QStringLiteral("window.highEntropy")).toString();
        QVERIFY2(highEntropy.contains(QLatin1String("\"platform\":\"Android\"")), qPrintable(highEntropy));
        QVERIFY2(highEntropy.contains(QLatin1String("\"platformVersion\":\"10.0.0\"")), qPrintable(highEntropy));
    }

    void switchingOffRestoresDesktopValues()
    {
        WebPage page(profile.get());
        page.setMobile(true);
        QVERIFY(load(&page, server.url(QStringLiteral("/"))));
        page.setMobile(false);
        server.requests.clear();
        QVERIFY(reload(&page));
        QTRY_VERIFY_WITH_TIMEOUT(server.requests.contains(QStringLiteral("/")), 10000);
        const Headers headers = server.requests.value(QStringLiteral("/"));
        QVERIFY(!headers.value("user-agent").contains("Android"));
        QVERIFY(headers.value("sec-ch-ua-mobile") != "?1");
        QVERIFY(!evaluate(&page, QStringLiteral("navigator.userAgent")).toString().contains(QLatin1String("Android")));
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.mobile")).toBool(), false);
    }
};

MP_WEB_TEST_MAIN(TestMobileMode)
#include "tst_mobile_mode.moc"
