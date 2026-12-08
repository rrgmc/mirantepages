#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <functional>

namespace mirantepages {

// Web addresses opened from outside the app: given on the command line,
// handed over by a later start, or sent by the system as a QFileOpenEvent,
// as macOS does for a link. Only http and https addresses are kept. They wait
// until a handler is set and no modal dialog is open, then go to the handler
// together, in the order they came. Addresses that come while the handler
// runs, as while its dialog is open, go to it in a later call. See decision
// 0042.
class OpenedAddresses : public QObject {
    Q_OBJECT
public:
    explicit OpenedAddresses(QObject *parent = nullptr);
    ~OpenedAddresses() override;

    // The http and https addresses among the arguments, as given on the
    // command line, in order.
    static QList<QUrl> webAddresses(const QStringList &arguments);
    static bool isWebAddress(const QUrl &url);

    // Adds the web addresses among urls. The handler is called later, from
    // the event loop.
    void add(const QList<QUrl> &urls);
    QList<QUrl> pending() const;

    // Unset, the default, the addresses wait.
    void setHandler(std::function<void(const QList<QUrl> &urls)> handler);
    // Says whether the addresses must wait, as for an open dialog or menu.
    // The default asks QApplication::activeModalWidget() and
    // activePopupWidget(); tests replace it.
    void setBusy(std::function<bool()> busy);

protected:
    // Takes the web addresses of QFileOpenEvent. Install it on the
    // application.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void schedule(int delayMs);
    void deliver();

    QList<QUrl> m_pending;
    std::function<void(const QList<QUrl> &urls)> m_handler;
    std::function<bool()> m_busy;
    QTimer m_timer;
    bool m_delivering = false;
};

} // namespace mirantepages
