// Adapted from mirante-core src/web/SingleInstance.h.
#pragma once

#include <QLockFile>
#include <QObject>
#include <QList>
#include <QString>
#include <QUrl>

#include <memory>

class QDeadlineTimer;
class QJsonObject;
class QLocalServer;
class QLocalSocket;

namespace mirantepages {

// Keeps one Mirante Pages process per web data folder, the folder that holds
// the profiles' logins. Qt WebEngine does not stop two processes from using
// the same profile folders, and two would damage each other's cookie and
// site databases. See docs/web-views.md#profiles.
//
// The process that takes the lock, ".lock" in the folder, also listens on a
// local server named after the folder. A later start that finds the lock
// held hands over to it: it sends the workspace given with --workspace, if
// any, and the web addresses given to open, and exits. The holder then emits
// activationRequested(). A start with --quit asks the holder to quit instead,
// as the Windows setup does before it replaces the files.
class SingleInstance : public QObject {
    Q_OBJECT
public:
    // The folder is made if it is missing.
    explicit SingleInstance(const QString &webDataFolder, QObject *parent = nullptr);
    ~SingleInstance() override;

    // Takes the lock and starts listening for later starts. A lock left by a
    // process that no longer runs is taken over. False when another process
    // holds the lock, or the folder cannot be written.
    bool tryLock();
    bool isLocked() const;
    // True when tryLock() failed because another process holds the lock.
    bool heldElsewhere() const;

    // Sends the workspace folder, or an empty string for none, and the
    // addresses to open, to the process holding the lock, and waits for its
    // answer. Retries the connection until the timeout. True when the holder
    // confirmed. Blocks; it needs no event loop.
    bool handOver(const QString &workspaceFolder, const QList<QUrl> &addresses = {},
                  int timeoutMs = 5000) const;

    // Asks the process holding the lock of the web data folder to quit, and
    // waits until it ends: it keeps the connection open until then. True
    // when it ended within the timeout, or nothing listens. Takes no lock and
    // makes no folder, so the elevated setup can call it. Blocks; it needs no
    // event loop.
    static bool askToQuit(const QString &webDataFolder, int timeoutMs = 10000);

    // "mirantepages-" and a hash of the folder's absolute path and the
    // user's home folder.
    static QString serverName(const QString &webDataFolder);

signals:
    // A later start handed over. workspaceFolder is the absolute path given
    // with its --workspace, or empty; addresses are the ones it was given to
    // open, in order, without those that are not valid.
    void activationRequested(const QString &workspaceFolder, const QList<QUrl> &addresses);
    // A later start asked this process to quit, with --quit. Its connection
    // stays open until this object, and so the server, goes away.
    void quitRequested();

private:
    void acceptConnection();
    // Writes one message and reads the holder's answer. True when it is "ok".
    static bool send(QLocalSocket &socket, const QJsonObject &message, const QDeadlineTimer &deadline);

    QString m_folder;
    QLockFile m_lock;
    std::unique_ptr<QLocalServer> m_server;
};

} // namespace mirantepages
