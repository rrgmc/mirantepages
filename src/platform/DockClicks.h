#pragma once

namespace mirantepages::platform {

// Tells a Dock click on the app in front from a click that brings the app to
// the front. macOS sends the same event for both, just after it makes the app
// active, and the app can handle that event late: the event waits while the app
// is busy, such as while it shows its window.
//
// So this counts only the time the app's event loop has spent waiting for
// events since the app came to the front. While the app is busy that time
// stands still, so every click that waited meanwhile still counts as one that
// brings the app to the front.
//
// Times are in seconds, from any clock that does not go back. Only
// Tray_macos.mm uses this. It is shared code, so it is tested on every system.
// See docs/decisions/0112-dock-clicks-are-told-apart-by-idle-time.md.
class DockClicks
{
public:
    // How long the event loop must have waited since the app came to the front
    // before a click counts as one on the app in front.
    static constexpr double settleTime = 0.5;

    // macOS told the app that it became the active app, or was unhidden.
    void cameToFront();
    // macOS told the app that it is no longer the active app, or was hidden.
    void leftFront();

    // The event loop starts to wait for an event, and stops waiting.
    void waitStarted(double now);
    void waitEnded(double now);

    // Whether a click handled now was made on the app in front.
    bool clickIsInFront() const;

private:
    bool m_inFront = false;
    double m_waited = 0;
    double m_waitStart = -1;    // negative while the event loop is not waiting
};

} // namespace mirantepages::platform
