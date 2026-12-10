// Tests the reported Chrome version: the pure helpers, and a page made to
// report a newer version. Against a local HTTP server, it checks the user
// agent and the client hints of the page, of its image after the server asks
// for the full version list, of both requests of a redirect, and what its
// JavaScript sees, while another
// page of the same profile keeps the engine's version. Pages use a profile
// that keeps nothing.
#include "web/ChromeVersion.h"
#include "web/PageIdentity.h"
#include "web/ProfileManager.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QHash>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

#include <memory>

using namespace mirantepages;

namespace {

using Headers = QHash<QByteArray, QByteArray>;

const QString kAgent = QStringLiteral("Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
                                      "(KHTML, like Gecko) Chrome/134.0.0.0 Safari/537.36");

// A tiny HTTP server on 127.0.0.1 that keeps the headers of the last request
// for each path. "/" is a page with an image, and asks for the full version
// list of the client hints. "/go" redirects to "/".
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
        const QString path = QString::fromLatin1(first.value(1)).section(QLatin1Char('?'), 0, 0);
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
        QByteArray extra;
        if (path == QLatin1String("/go")) {
            // A redirect to the page, as a sign-in goes through.
            socket->write("HTTP/1.1 302 Found\r\nLocation: /\r\nCache-Control: no-store\r\n"
                          "Connection: close\r\nContent-Length: 0\r\n\r\n");
            socket->disconnectFromHost();
            return;
        }
        if (path == QLatin1String("/image.svg")) {
            type = "image/svg+xml";
            body = "<svg xmlns='http://www.w3.org/2000/svg' width='4' height='4'/>";
        } else {
            body = "<html><body><img src='/image.svg'></body></html>";
            extra = "Accept-CH: Sec-CH-UA-Full-Version-List, Sec-CH-UA-Full-Version\r\n";
        }
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nCache-Control: no-store\r\n" + extra
                      + "Connection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n"
                      + body);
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

// The version of a brand in navigator.userAgentData.brands.
QString brandVersion(QWebEnginePage *page, const QString &brand)
{
    return evaluate(page, QStringLiteral("(navigator.userAgentData.brands.find(b => b.brand === '%1') || {}).version "
                                         "|| ''")
                              .arg(brand))
        .toString();
}

} // namespace

class TestChromeVersion : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    Server server;

private slots:
    void initTestCase()
    {
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
        profile->setHttpUserAgent(cleanUserAgent(profile->httpUserAgent()));
        QVERIFY(server.listen());
    }

    void cleanupTestCase() { profile.reset(); }

    void majors()
    {
        QCOMPARE(chromeMajor(QStringLiteral("134.0.6998.208")), 134);
        QCOMPARE(chromeMajor(QStringLiteral("150")), 150);
        QCOMPARE(chromeMajor(QString()), 0);
        QCOMPARE(chromeMajor(QStringLiteral("x.1")), 0);
        QVERIFY(engineChromeMajor() > 0);
    }

    void userAgents()
    {
        QCOMPARE(chromeMajorOfUserAgent(kAgent), 134);
        QCOMPARE(chromeMajorOfUserAgent(QStringLiteral("Mozilla/5.0")), 0);
        const QString newer = userAgentWithChromeMajor(kAgent, 150);
        QCOMPARE(newer, QString(kAgent).replace(QStringLiteral("Chrome/134.0.0.0"), QStringLiteral("Chrome/150.0.0.0")));
        QCOMPARE(userAgentWithChromeMajor(QStringLiteral("x Chrome/134.0.6998.208 y"), 150),
                 QStringLiteral("x Chrome/150.0.0.0 y"));
        QCOMPARE(userAgentWithChromeMajor(QStringLiteral("Mozilla/5.0"), 150), QStringLiteral("Mozilla/5.0"));
    }

    void identityUserAgents()
    {
        QCOMPARE(identityUserAgent(kAgent, PageIdentity{}), kAgent);
        QCOMPARE(identityUserAgent(kAgent, PageIdentity{false, 150}), userAgentWithChromeMajor(kAgent, 150));
        // Not newer than the profile's: the profile's.
        QCOMPARE(identityUserAgent(kAgent, PageIdentity{false, 120}), kAgent);
        const QString mobile = identityUserAgent(kAgent, PageIdentity{true, 150});
        QVERIFY(mobile.contains(QLatin1String("Android")));
        QVERIFY(mobile.contains(QLatin1String("Chrome/150.0.0.0")));
        QVERIFY(identityUserAgent(kAgent, PageIdentity{true, 0}).contains(QLatin1String("Chrome/134.0.0.0")));
    }

    void clientHints()
    {
        const QByteArray brands = R"("Chromium";v="134", "Not:A-Brand";v="24", "Google Chrome";v="134")";
        QCOMPARE(clientHintWithChromeMajor(brands, 150, false),
                 QByteArray(R"("Chromium";v="150", "Not:A-Brand";v="24", "Google Chrome";v="150")"));
        const QByteArray list = R"("Chromium";v="134.0.6998.208", "Not:A-Brand";v="24.0.0.0")";
        QCOMPARE(clientHintWithChromeMajor(list, 150, true),
                 QByteArray(R"("Chromium";v="150.0.0.0", "Not:A-Brand";v="24.0.0.0")"));
        QCOMPARE(clientHintWithChromeMajor(QByteArray(), 150, false), QByteArray());
    }

    void estimate()
    {
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 1, 1)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 2)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 29)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 30)), 144);
        QCOMPARE(estimatedStableChromeMajor(QDate(2026, 12, 9)), 156);
    }

    // A version that is not newer than the engine's leaves the page plain.
    void notNewerIsTheEngines()
    {
        WebPage page(profile.get());
        page.setChromeMajor(engineChromeMajor());
        QCOMPARE(page.chromeMajor(), 0);
        QVERIFY(page.scripts().toList().isEmpty());
        page.setChromeMajor(engineChromeMajor() + 10);
        QCOMPARE(page.chromeMajor(), engineChromeMajor() + 10);
        QCOMPARE(page.scripts().toList().size(), 1);
        page.setChromeMajor(0);
        QCOMPARE(page.chromeMajor(), 0);
        QVERIFY(page.scripts().toList().isEmpty());
    }

    // A page that reports a newer version sends it in its user agent and
    // client hints and shows it to JavaScript; another page of the same
    // profile keeps the engine's.
    void onlyThatPageReportsIt()
    {
        const int engine = engineChromeMajor();
        const int newer = engine + 10;
        const QByteArray newerAgent = QByteArray("Chrome/") + QByteArray::number(newer) + ".0.0.0";

        WebPage page(profile.get());
        page.setChromeMajor(newer);
        server.requests.clear();
        QVERIFY(load(&page, server.url(QStringLiteral("/"))));
        QTRY_VERIFY_WITH_TIMEOUT(server.requests.contains(QStringLiteral("/image.svg")), 10000);
        for (const QString &path : {QStringLiteral("/"), QStringLiteral("/image.svg")}) {
            const Headers headers = server.requests.value(path);
            QVERIFY2(headers.value("user-agent").contains(newerAgent), headers.value("user-agent").constData());
            const QByteArray brands = headers.value("sec-ch-ua");
            QVERIFY2(brands.contains(QByteArray("\"Chromium\";v=\"") + QByteArray::number(newer) + '"'),
                     brands.constData());
            QVERIFY2(!brands.contains(QByteArray("\"Chromium\";v=\"") + QByteArray::number(engine) + '"'),
                     brands.constData());
        }
        // The image comes after the page asked for the full version list.
        const Headers image = server.requests.value(QStringLiteral("/image.svg"));
        const QByteArray list = image.value("sec-ch-ua-full-version-list");
        QVERIFY2(list.contains(QByteArray("\"Chromium\";v=\"") + QByteArray::number(newer) + ".0.0.0\""),
                 list.constData());
        QCOMPARE(image.value("sec-ch-ua-full-version"), QByteArray("\"") + QByteArray::number(newer) + ".0.0.0\"");

        QVERIFY(evaluate(&page, QStringLiteral("navigator.userAgent")).toString().contains(QString::fromLatin1(newerAgent)));
        QCOMPARE(brandVersion(&page, QStringLiteral("Chromium")), QString::number(newer));
        // Still the desktop version, and the browser's own object.
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.mobile")).toBool(), false);
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData instanceof NavigatorUAData")).toBool(), true);
        QVERIFY(evaluate(&page, QStringLiteral("JSON.stringify(navigator.userAgentData)"))
                    .toString()
                    .contains(QStringLiteral("\"version\":\"%1\"").arg(newer)));
        evaluate(&page, QStringLiteral("navigator.userAgentData.getHighEntropyValues(['fullVersionList', "
                                       "'uaFullVersion']).then(v => { window.highEntropy = JSON.stringify(v); }); 0"));
        QTRY_VERIFY_WITH_TIMEOUT(!evaluate(&page, QStringLiteral("window.highEntropy || ''")).toString().isEmpty(),
                                 10000);
        const QString highEntropy = evaluate(&page, QStringLiteral("window.highEntropy")).toString();
        QVERIFY2(highEntropy.contains(QStringLiteral("\"uaFullVersion\":\"%1.0.0.0\"").arg(newer)),
                 qPrintable(highEntropy));
        QVERIFY2(highEntropy.contains(QStringLiteral("{\"brand\":\"Chromium\",\"version\":\"%1.0.0.0\"}").arg(newer)),
                 qPrintable(highEntropy));

        WebPage plain(profile.get());
        server.requests.clear();
        QVERIFY(load(&plain, server.url(QStringLiteral("/"))));
        const Headers headers = server.requests.value(QStringLiteral("/"));
        QVERIFY(!headers.value("user-agent").contains(newerAgent));
        QVERIFY(headers.value("sec-ch-ua").contains(QByteArray("\"Chromium\";v=\"") + QByteArray::number(engine) + '"'));
        QCOMPARE(brandVersion(&plain, QStringLiteral("Chromium")), QString::number(engine));
    }

    // Both requests of a redirect carry the newer user agent, and the page
    // shows it to JavaScript. The request after the redirect gets its client
    // hints from Chromium after the interceptor, with the engine's version,
    // so they are not checked.
    void redirectKeepsTheUserAgent()
    {
        const int newer = engineChromeMajor() + 10;
        WebPage page(profile.get());
        page.setChromeMajor(newer);
        server.requests.clear();
        QVERIFY(load(&page, server.url(QStringLiteral("/go"))));
        QCOMPARE(page.url(), server.url(QStringLiteral("/")));
        for (const QString &path : {QStringLiteral("/go"), QStringLiteral("/")}) {
            const QByteArray userAgent = server.requests.value(path).value("user-agent");
            QVERIFY2(userAgent.contains(QByteArray("Chrome/") + QByteArray::number(newer) + ".0.0.0"),
                     qPrintable(path + QLatin1Char(' ') + QString::fromLatin1(userAgent)));
        }
        const QByteArray brands = server.requests.value(QStringLiteral("/go")).value("sec-ch-ua");
        QVERIFY2(brands.contains(QByteArray("\"Chromium\";v=\"") + QByteArray::number(newer) + '"'), brands.constData());
        QCOMPARE(brandVersion(&page, QStringLiteral("Chromium")), QString::number(newer));
    }

    // A page in mobile version reports the newer version in its Android
    // user agent.
    void mobilePage()
    {
        const int newer = engineChromeMajor() + 10;
        WebPage page(profile.get());
        page.setMobile(true);
        page.setChromeMajor(newer);
        server.requests.clear();
        QVERIFY(load(&page, server.url(QStringLiteral("/"))));
        const QByteArray userAgent = server.requests.value(QStringLiteral("/")).value("user-agent");
        QVERIFY2(userAgent.contains("Android"), userAgent.constData());
        QVERIFY2(userAgent.contains(QByteArray("Chrome/") + QByteArray::number(newer) + ".0.0.0"), userAgent.constData());
        QCOMPARE(brandVersion(&page, QStringLiteral("Chromium")), QString::number(newer));
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.mobile")).toBool(), true);
    }
};

MP_WEB_TEST_MAIN(TestChromeVersion)
#include "tst_chrome_version.moc"
