#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class QScreen;
class QWidget;

namespace mirantepages {

// A log of where the main window is, to find out why it sometimes shows on
// another monitor after a monitor was switched off or taken by a KVM switch.
// Each line has the time, what happened, the window's place as Qt and the
// system have it, and every screen. The app records hiding to the tray,
// bringing to the front, and moves while hidden; the log itself records the
// screens that come, go or change. Past maxSize bytes the file becomes
// <file>.1 and a new one starts. See docs/ui.md#tray-and-global-hotkey.
class WindowPlaceLog : public QObject {
    Q_OBJECT
public:
    WindowPlaceLog(const QString &path, QWidget *window, qint64 maxSize = 256 * 1024, QObject *parent = nullptr);

    void record(const QString &event);

    QString path() const { return m_path; }

    // The window's place and the screens, as a line of the log has them
    // after the event.
    static QString describe(QWidget *window);

private:
    void watchScreen(QScreen *screen);

    QString m_path;
    QPointer<QWidget> m_window;
    qint64 m_maxSize;
};

} // namespace mirantepages
