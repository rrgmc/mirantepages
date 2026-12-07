#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

namespace mirantepages {

// The native messaging host's work: relays messages between Chrome and the
// app's QLocalServer, and connects again when the app is not running. It
// does not touch standard input and output: fromChrome() takes one message
// from Chrome and toChrome() gives one, so tests drive it without a
// process. See docs/plans/m4-browser-extension.md#hostrelay.
//
// - start() connects. On success it emits appStatus with running true; when
//   a connection fails, or an open one closes, appStatus with running false,
//   once per change and after the first failed attempt; then it tries again
//   every retry interval.
// - startApp is answered here: running true at once when connected; else
//   the launcher starts the app and the answer comes once connected, or with
//   running false after the start time limit or when the launcher fails.
// - Other messages go to the app as lines. While not connected, a request
//   (with an "id") gets the error appNotRunning; other messages are dropped.
// - Messages that are not JSON objects are dropped. A line from the app over
//   framing::kMaxToChrome is dropped; with a "replyTo", Chrome gets the
//   error tooLarge instead.
class HostRelay : public QObject {
    Q_OBJECT
public:
    explicit HostRelay(const QString &serverName, QObject *parent = nullptr);
    ~HostRelay() override;

    // Starts the app; false when it could not. The default calls
    // platform::launchApp() with QCoreApplication::applicationDirPath().
    void setLauncher(std::function<bool()> launcher);
    void setRetryInterval(int ms);       // 2000 by default
    void setStartPollInterval(int ms);   // 500 by default: how often to try while the app starts
    void setStartTimeout(int ms);        // 20000 by default

    void start();
    bool isConnected() const;

public slots:
    // One message from Chrome, as UTF-8 JSON.
    void fromChrome(const QByteArray &json);

signals:
    // One message for Chrome, as compact UTF-8 JSON, at most kMaxToChrome.
    void toChrome(const QByteArray &json);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
