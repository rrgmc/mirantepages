// Tests the engine's own user agent on the origins that want it, such as
// Google's sign-in pages. The pure helpers, and pages against two local HTTP
// servers: one whose origin is on the list, and one whose origin is not. It
// checks the header and JavaScript on both, across redirects in both
// directions, in a blank frame, and on pages with an identity of their own.
// Pages use a profile that keeps nothing.
#include "web/ChromeVersion.h"
#include "web/EngineIdentity.h"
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

#include <memory>

using namespace mirantepages;

namespace {

// A tiny HTTP server on 127.0.0.1 that keeps the user agent of the last
// request for each path. "/go" redirects to redirectTo; any other path is a
// page with an image and a blank frame.
class Server : public QObject {
public:
    Server()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    bool listen() { return server.listen(QHostAddress::LocalHost); }
    QString origin() const { return QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()); }
    QUrl url(const QString &path) const { return QUrl(origin() + path); }

    QHash<QString, QString> userAgents;
    QUrl redirectTo;

private:
    void read(QTcpSocket *socket)
    {
        QByteArray buffer = socket->property("buffer").toByteArray() + socket->readAll();
        socket->setProperty("buffer", buffer);
        const qsizetype end = buffer.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        const QList<QByteArray> lines = buffer.left(end).split('\n');
        const QString path = QString::fromLatin1(lines.value(0).split(' ').value(1));
        for (const QByteArray &line : lines) {
            if (line.toLower().startsWith("user-agent:"))
                userAgents.insert(path, QString::fromLatin1(line.mid(line.indexOf(':') + 1).trimmed()));
        }
        QByteArray head = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n";
        QByteArray body = "<html><body><img src='/image'><iframe></iframe></body></html>";
        if (path == QLatin1String("/go")) {
            head = "HTTP/1.1 302 Found\r\nLocation: " + redirectTo.toEncoded() + "\r\n";
            body.clear();
        }
        socket->write(head + "Cache-Control: no-store\r\nConnection: close\r\nContent-Length: "
                      + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        socket->disconnectFromHost();
    }

    QTcpServer server;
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

const QString kPath = QStringLiteral("/page");
const QString kImage = QStringLiteral("/image");
const QString kGo = QStringLiteral("/go");
const QString kScriptAgent = QStringLiteral("navigator.userAgent");

} // namespace

class TestEngineIdentity : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    Server listed;
    Server other;
    QString engineAgent;
    QString cleanAgent;

private slots:
    void initTestCase()
    {
        QVERIFY(listed.listen());
        QVERIFY(other.listen());
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
        engineAgent = profile->httpUserAgent();
        cleanAgent = cleanUserAgent(engineAgent);
        QVERIFY(engineAgent.contains(QLatin1String("QtWebEngine/")));
        setEngineIdentity(profile.get(), engineAgent, cleanAgent, {listed.origin()});
    }

    void init()
    {
        listed.userAgents.clear();
        other.userAgents.clear();
    }

    void cleanupTestCase() { profile.reset(); }

    void origins()
    {
        QCOMPARE(originOf(QUrl(QStringLiteral("https://accounts.google.com/v3/signin?x=1"))),
                 QStringLiteral("https://accounts.google.com"));
        QCOMPARE(originOf(QUrl(QStringLiteral("https://Accounts.Google.com:443/"))),
                 QStringLiteral("https://accounts.google.com"));
        QCOMPARE(originOf(QUrl(QStringLiteral("http://127.0.0.1:81/"))), QStringLiteral("http://127.0.0.1:81"));

        const QStringList list = engineIdentityOrigins();
        QVERIFY(list.contains(originOf(QUrl(QStringLiteral("https://accounts.google.com/signin")))));
        QVERIFY(list.contains(originOf(QUrl(QStringLiteral("https://accounts.youtube.com/")))));
        for (const char *address : {"http://accounts.google.com/", "https://mail.google.com/",
                                    "https://accounts.google.com.example.com/", "https://accounts.google.com:444/"})
            QVERIFY2(!list.contains(originOf(QUrl(QString::fromLatin1(address)))), address);
    }

    void profileKeepsTheOrigins()
    {
        QCOMPARE(engineIdentityOrigins(profile.get()), QStringList{listed.origin()});
        QWebEngineProfile plain;
        QVERIFY(engineIdentityOrigins(&plain).isEmpty());
        QVERIFY(engineIdentityOrigins(nullptr).isEmpty());
    }

    // The header and JavaScript name the engine on the listed origin only.
    void onlyTheListedOriginSeesTheEngine()
    {
        WebPage page(profile.get());
        QVERIFY(load(&page, listed.url(kPath)));
        QCOMPARE(listed.userAgents.value(kPath), engineAgent);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), engineAgent);
        QCOMPARE(evaluate(&page, QStringLiteral("'Mozilla/' + navigator.appVersion")).toString(), engineAgent);

        QVERIFY(load(&page, other.url(kPath)));
        QCOMPARE(other.userAgents.value(kPath), cleanAgent);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), cleanAgent);
    }

    // A blank frame says what the page around it says.
    void blankFrame()
    {
        WebPage page(profile.get());
        const QString frameAgent = QStringLiteral("frames[0].navigator.userAgent");
        QVERIFY(load(&page, listed.url(kPath)));
        QCOMPARE(evaluate(&page, frameAgent).toString(), engineAgent);
        QVERIFY(load(&page, other.url(kPath)));
        QCOMPARE(evaluate(&page, frameAgent).toString(), cleanAgent);
    }

    // A site sends the user to the sign-in page, and it sends them back. Qt
    // ignores the headers set on the request that follows a redirect
    // (docs/external-bugs.md), so the image shows what later requests send.
    void redirects()
    {
        WebPage page(profile.get());
        other.redirectTo = listed.url(kPath);
        QVERIFY(load(&page, other.url(kGo)));
        QCOMPARE(page.url(), listed.url(kPath));
        QCOMPARE(other.userAgents.value(kGo), cleanAgent);
        QCOMPARE(listed.userAgents.value(kImage), engineAgent);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), engineAgent);

        listed.redirectTo = other.url(kPath);
        QVERIFY(load(&page, listed.url(kGo)));
        QCOMPARE(page.url(), other.url(kPath));
        QCOMPARE(listed.userAgents.value(kGo), engineAgent);
        QCOMPARE(other.userAgents.value(kImage), cleanAgent);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), cleanAgent);
    }

    // The mobile version and a newer Chrome version stay off the listed
    // origin, also across redirects.
    void pagesWithTheirOwnIdentity_data()
    {
        QTest::addColumn<bool>("mobile");
        QTest::addColumn<int>("major");
        QTest::newRow("newer Chrome") << false << engineChromeMajor() + 10;
        QTest::newRow("mobile") << true << 0;
    }

    void pagesWithTheirOwnIdentity()
    {
        QFETCH(bool, mobile);
        QFETCH(int, major);
        WebPage page(profile.get());
        page.setMobile(mobile);
        page.setChromeMajor(major);
        const QString own = identityUserAgent(cleanAgent, PageIdentity{mobile, major});
        QVERIFY(own != cleanAgent);

        other.redirectTo = listed.url(kPath);
        QVERIFY(load(&page, other.url(kGo)));
        QCOMPARE(other.userAgents.value(kGo), own);
        QCOMPARE(listed.userAgents.value(kImage), engineAgent);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), engineAgent);
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.mobile")).toBool(), false);
        QCOMPARE(evaluate(&page, QStringLiteral("navigator.userAgentData.brands.find(b => b.brand === 'Chromium')"
                                                ".version")).toString(),
                 QString::number(engineChromeMajor()));

        listed.redirectTo = other.url(kPath);
        QVERIFY(load(&page, listed.url(kGo)));
        QCOMPARE(other.userAgents.value(kImage), own);
        QCOMPARE(evaluate(&page, kScriptAgent).toString(), own);
    }
};

MP_WEB_TEST_MAIN(TestEngineIdentity)
#include "tst_engine_identity.moc"
