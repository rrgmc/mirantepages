#include "host/HostRelay.h"

#include "host/NativeFraming.h"
#include "platform/base/AppLauncher.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
#include <QLocalSocket>
#include <QTimer>
#include <QtDebug>

#include <optional>
#include <utility>

namespace mirantepages {

namespace {

QJsonObject parseObject(const QByteArray &json, bool *ok)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    *ok = error.error == QJsonParseError::NoError && document.isObject();
    return *ok ? document.object() : QJsonObject();
}

QByteArray compact(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

} // namespace

struct HostRelay::Private {
    explicit Private(HostRelay *relay) : q(relay) {}

    void connectToApp();
    void connectionLost();
    void readFromApp();
    void handleStartApp(const QJsonValue &id);
    void answerStartApp(const QJsonValue &id, bool running);
    void answerWaiting(bool running);
    void sendError(const QJsonValue &replyTo, const QString &code, const QString &text);
    void report(bool running);

    HostRelay *q;
    QString serverName;
    std::function<bool()> launcher;
    int retryInterval = 2000;
    int startPollInterval = 500;

    // The current socket, while connecting or connected.
    QLocalSocket *socket = nullptr;
    bool connected = false;
    framing::LineDecoder decoder;
    // The last appStatus sent to Chrome; none before the first.
    std::optional<bool> reported;

    // Tries to connect again after a failure or a disconnection.
    QTimer retryTimer;
    // Ends the wait for an app that startApp started.
    QTimer startTimer;
    // True from a successful launch until the app answers or the time is up.
    bool starting = false;
    // The ids of the startApp requests that wait for the app.
    QList<QJsonValue> startWaiting;
};

HostRelay::HostRelay(const QString &serverName, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(this))
{
    d->serverName = serverName;
    d->launcher = [] { return platform::launchApp(QCoreApplication::applicationDirPath()); };
    d->retryTimer.setSingleShot(true);
    d->startTimer.setSingleShot(true);
    d->startTimer.setInterval(20000);

    connect(&d->retryTimer, &QTimer::timeout, this, [this] { d->connectToApp(); });
    connect(&d->startTimer, &QTimer::timeout, this, [this] { d->answerWaiting(false); });
}

HostRelay::~HostRelay()
{
    // The socket may emit while it is deleted; nothing must reach this
    // half-destroyed relay.
    if (d->socket) {
        d->socket->disconnect(this);
        delete d->socket;
        d->socket = nullptr;
    }
}

void HostRelay::setLauncher(std::function<bool()> launcher) { d->launcher = std::move(launcher); }
void HostRelay::setRetryInterval(int ms) { d->retryInterval = ms; }
void HostRelay::setStartPollInterval(int ms) { d->startPollInterval = ms; }
void HostRelay::setStartTimeout(int ms) { d->startTimer.setInterval(ms); }

void HostRelay::start() { d->connectToApp(); }

bool HostRelay::isConnected() const { return d->connected; }

void HostRelay::fromChrome(const QByteArray &json)
{
    bool ok = false;
    const QJsonObject message = parseObject(json, &ok);
    if (!ok) {
        qWarning("mirantepages-host: dropped a message from Chrome that is not a JSON object");
        return;
    }
    const QJsonValue id = message.value(QLatin1String("id"));

    if (message.value(QLatin1String("type")).toString() == QLatin1String("startApp")) {
        d->handleStartApp(id);
        return;
    }

    if (d->connected) {
        // Chrome sends compact JSON, which holds no raw newline. Anything
        // else is written again in compact form, so the line stays one
        // message.
        d->socket->write(framing::frameLine(json.contains('\n') ? compact(message) : json));
        return;
    }
    if (!id.isUndefined())
        d->sendError(id, QStringLiteral("appNotRunning"), tr("Mirante Pages is not running."));
}

void HostRelay::Private::handleStartApp(const QJsonValue &id)
{
    if (connected) {
        answerStartApp(id, true);
        return;
    }
    if (starting) {
        // The app is already starting: this request waits for it too.
        if (!id.isUndefined())
            startWaiting.append(id);
        return;
    }
    if (!launcher || !launcher()) {
        answerStartApp(id, false);
        return;
    }
    starting = true;
    if (!id.isUndefined())
        startWaiting.append(id);
    startTimer.start();
    // Try at once, then every poll interval until the app answers.
    retryTimer.stop();
    connectToApp();
}

void HostRelay::Private::answerStartApp(const QJsonValue &id, bool running)
{
    if (id.isUndefined())
        return;
    QJsonObject answer;
    answer.insert(QLatin1String("type"), QStringLiteral("startApp"));
    answer.insert(QLatin1String("replyTo"), id);
    answer.insert(QLatin1String("running"), running);
    emit q->toChrome(compact(answer));
}

void HostRelay::Private::answerWaiting(bool running)
{
    starting = false;
    startTimer.stop();
    const QList<QJsonValue> waiting = std::exchange(startWaiting, {});
    for (const QJsonValue &id : waiting)
        answerStartApp(id, running);
}

void HostRelay::Private::sendError(const QJsonValue &replyTo, const QString &code, const QString &text)
{
    QJsonObject error;
    error.insert(QLatin1String("type"), QStringLiteral("error"));
    error.insert(QLatin1String("replyTo"), replyTo);
    error.insert(QLatin1String("code"), code);
    error.insert(QLatin1String("message"), text);
    emit q->toChrome(compact(error));
}

void HostRelay::Private::report(bool running)
{
    if (reported == running)
        return;
    reported = running;
    QJsonObject status;
    status.insert(QLatin1String("type"), QStringLiteral("appStatus"));
    status.insert(QLatin1String("running"), running);
    emit q->toChrome(compact(status));
}

void HostRelay::Private::connectToApp()
{
    if (socket)
        return;   // connecting or connected
    auto *s = new QLocalSocket(q);
    socket = s;
    decoder = framing::LineDecoder();

    QObject::connect(s, &QLocalSocket::connected, q, [this, s] {
        if (s != socket)
            return;
        connected = true;
        retryTimer.stop();
        report(true);
        answerWaiting(true);
    });
    QObject::connect(s, &QLocalSocket::errorOccurred, q, [this, s] {
        // An open connection that fails also ends with disconnected().
        if (s != socket || connected)
            return;
        connectionLost();
    });
    QObject::connect(s, &QLocalSocket::disconnected, q, [this, s] {
        if (s != socket || !connected)
            return;
        connectionLost();
    });
    QObject::connect(s, &QLocalSocket::readyRead, q, [this, s] {
        if (s != socket)
            return;
        readFromApp();
    });

    s->connectToServer(serverName);
}

void HostRelay::Private::connectionLost()
{
    QLocalSocket *s = std::exchange(socket, nullptr);
    if (s) {
        s->disconnect(q);
        if (connected)
            s->abort();
        s->deleteLater();
    }
    connected = false;
    report(false);
    retryTimer.start(starting ? startPollInterval : retryInterval);
}

void HostRelay::Private::readFromApp()
{
    decoder.append(socket->readAll());
    QByteArray line;
    while (decoder.next(&line)) {
        if (line.size() > static_cast<qsizetype>(framing::kMaxToChrome)) {
            bool ok = false;
            const QJsonObject message = parseObject(line, &ok);
            const QJsonValue replyTo = message.value(QLatin1String("replyTo"));
            qWarning("mirantepages-host: dropped a message from the app above Chrome's limit");
            if (ok && !replyTo.isUndefined())
                sendError(replyTo, QStringLiteral("tooLarge"), HostRelay::tr("The answer is too large for Chrome."));
            continue;
        }
        if (!framing::isJsonObject(line)) {
            qWarning("mirantepages-host: dropped a line from the app that is not a JSON object");
            continue;
        }
        emit q->toChrome(line);
        // A slot of toChrome() may have ended the connection.
        if (!socket)
            return;
    }
    if (decoder.failed()) {
        qWarning("mirantepages-host: a line from the app is too long; connecting again");
        connectionLost();
    }
}

} // namespace mirantepages
