// Adapted from mirante-core src/web/SingleInstance.cpp.
#include "web/SingleInstance.h"

#include "platform/base/FileNames.h"

#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QThread>
#include <QTimer>

namespace mirantepages {

namespace {

// The hand-over is one line of JSON from the later start, such as
// {"workspace":"C:/work","addresses":["https://example.com/"]}, or
// {"quit":true} from --quit, answered with "ok". Longer messages are refused.
constexpr qsizetype kMaxMessage = 1024 * 1024;
const QByteArray kAnswer = QByteArrayLiteral("ok\n");
const QString kWorkspaceKey = QStringLiteral("workspace");
const QString kAddressesKey = QStringLiteral("addresses");
const QString kQuitKey = QStringLiteral("quit");
// How long the holder keeps a connection open after answering.
constexpr int kCloseAfterMs = 10000;

// The milliseconds left, at least 1, for the socket's wait functions.
int remaining(const QDeadlineTimer &deadline)
{
    return int(qMax<qint64>(1, deadline.remainingTime()));
}

QString normalisedFolder(const QString &folder)
{
    const QString absolute = QDir::cleanPath(QFileInfo(folder).absoluteFilePath());
    QString path = QFileInfo(absolute).canonicalFilePath();
    if (path.isEmpty())
        path = absolute;
    if (platform::fileNamesIgnoreCase())
        path = path.toLower();
    return path;
}

} // namespace

SingleInstance::SingleInstance(const QString &webDataFolder, QObject *parent)
    : QObject(parent), m_folder(webDataFolder), m_lock(QDir(webDataFolder).filePath(QStringLiteral(".lock")))
{
    QDir().mkpath(m_folder);
    // The lock is held as long as the app runs, so its age says nothing. A
    // lock is still taken over when the process that wrote it no longer runs.
    m_lock.setStaleLockTime(0);
}

SingleInstance::~SingleInstance() = default;

bool SingleInstance::tryLock()
{
    if (m_lock.isLocked())
        return true;
    if (!m_lock.tryLock(0))
        return false;

    m_server = std::make_unique<QLocalServer>();
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_server.get(), &QLocalServer::newConnection, this, &SingleInstance::acceptConnection);
    const QString name = serverName(m_folder);
    // A crashed holder can leave its socket file behind on macOS and Linux.
    // Holding the lock means no other process listens on this name.
    QLocalServer::removeServer(name);
    if (!m_server->listen(name))
        qWarning("Later starts cannot hand over: %ls", qUtf16Printable(m_server->errorString()));
    return true;
}

bool SingleInstance::isLocked() const
{
    return m_lock.isLocked();
}

bool SingleInstance::heldElsewhere() const
{
    return !m_lock.isLocked() && m_lock.error() == QLockFile::LockFailedError;
}

bool SingleInstance::handOver(const QString &workspaceFolder, const QList<QUrl> &addresses, int timeoutMs) const
{
    const QDeadlineTimer deadline(timeoutMs);
    const QString name = serverName(m_folder);
    QLocalSocket socket;
    for (;;) {
        socket.connectToServer(name);
        if (socket.waitForConnected(remaining(deadline)))
            break;
        socket.abort();
        if (deadline.hasExpired())
            return false;
        QThread::msleep(100);
    }

    QJsonObject message;
    if (!workspaceFolder.isEmpty())
        message.insert(kWorkspaceKey, workspaceFolder);
    if (!addresses.isEmpty()) {
        QJsonArray list;
        for (const QUrl &url : addresses)
            list.append(url.toString(QUrl::FullyEncoded));
        message.insert(kAddressesKey, list);
    }
    const bool answered = send(socket, message, deadline);
    socket.disconnectFromServer();
    return answered;
}

bool SingleInstance::askToQuit(const QString &webDataFolder, int timeoutMs)
{
    const QDeadlineTimer deadline(timeoutMs);
    QLocalSocket socket;
    socket.connectToServer(serverName(webDataFolder));
    // Nothing listens: no instance runs, or it does not answer, which the
    // caller ends otherwise.
    if (!socket.waitForConnected(remaining(deadline)))
        return true;
    if (!send(socket, QJsonObject{{kQuitKey, true}}, deadline))
        return socket.state() != QLocalSocket::ConnectedState;
    // The holder closes the connection only as it ends.
    return socket.state() != QLocalSocket::ConnectedState || socket.waitForDisconnected(remaining(deadline));
}

bool SingleInstance::send(QLocalSocket &socket, const QJsonObject &message, const QDeadlineTimer &deadline)
{
    socket.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
    // On Windows the write may be done already, and then there is nothing to
    // wait for.
    if (socket.bytesToWrite() > 0 && !socket.waitForBytesWritten(remaining(deadline)))
        return false;

    // The holder answers and leaves closing to this side. What was read is
    // still checked before a failed wait counts, in case the holder quit.
    QByteArray answer;
    for (;;) {
        answer += socket.readAll();
        if (answer.contains('\n'))
            break;
        if (deadline.hasExpired())
            return false;
        if (!socket.waitForReadyRead(remaining(deadline))) {
            answer += socket.readAll();
            if (answer.contains('\n'))
                break;
            if (socket.state() != QLocalSocket::ConnectedState)
                return false;
        }
    }
    return answer == kAnswer;
}

QString SingleInstance::serverName(const QString &webDataFolder)
{
    const QByteArray key = (normalisedFolder(webDataFolder) + QLatin1Char('\n') + QDir::homePath()).toUtf8();
    const QByteArray hash = QCryptographicHash::hash(key, QCryptographicHash::Sha256).left(16).toHex();
    return QStringLiteral("mirantepages-") + QString::fromLatin1(hash);
}

void SingleInstance::acceptConnection()
{
    while (QLocalSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            if (!socket->canReadLine()) {
                if (socket->bytesAvailable() > kMaxMessage)
                    socket->abort();
                return;
            }
            const QByteArray line = socket->readLine(kMaxMessage + 1);
            // A line cut at the limit is refused, not read in part.
            if (!line.endsWith('\n')) {
                socket->abort();
                return;
            }
            const QJsonObject message = QJsonDocument::fromJson(line).object();
            // One message per connection.
            disconnect(socket, &QLocalSocket::readyRead, this, nullptr);
            socket->write(kAnswer);
            socket->flush();
            // A start that asked to quit waits for this connection to close,
            // which it does when the server goes, as this process ends.
            if (message.value(kQuitKey).toBool()) {
                emit quitRequested();
                return;
            }
            // The later start closes the connection once it has read the
            // answer. Closing it here would lose the answer on Windows, where
            // disconnecting a pipe discards what the other end has not read.
            // A later start that never closes is cut off.
            QTimer::singleShot(kCloseAfterMs, socket, &QLocalSocket::abort);
            QList<QUrl> addresses;
            for (const QJsonValue &value : message.value(kAddressesKey).toArray()) {
                const QUrl url(value.toString(), QUrl::TolerantMode);
                if (url.isValid() && !url.isEmpty())
                    addresses << url;
            }
            emit activationRequested(message.value(kWorkspaceKey).toString(), addresses);
        });
    }
}

} // namespace mirantepages
