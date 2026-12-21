#include "platform/NativeWindowPlace.h"

#include <QGuiApplication>
#include <QWidget>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mirantepages::platform {

QString describeNativeWindowPlace(QWidget *window)
{
    // Only the Windows platform has an HWND behind winId(). Under another
    // platform, such as the offscreen one the tests use, it is not a handle.
    if (QGuiApplication::platformName() != QLatin1String("windows") || !window
        || !window->testAttribute(Qt::WA_WState_Created))
        return {};
    const auto hwnd = reinterpret_cast<HWND>(window->winId());
    RECT rect{};
    if (!GetWindowRect(hwnd, &rect))
        return {};
    QString text = QStringLiteral("(%1,%2)-(%3,%4) %5")
                       .arg(rect.left)
                       .arg(rect.top)
                       .arg(rect.right)
                       .arg(rect.bottom)
                       .arg(IsWindowVisible(hwnd) ? QStringLiteral("shown") : QStringLiteral("hidden"));
    if (IsZoomed(hwnd))
        text += QStringLiteral(" maximised");
    if (IsIconic(hwnd))
        text += QStringLiteral(" minimised");
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof monitor;
    if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL), &monitor))
        text += QStringLiteral(" on ") + QString::fromWCharArray(monitor.szDevice);
    else
        text += QStringLiteral(" on no monitor");
    return text;
}

} // namespace mirantepages::platform
