#include "platform/TitleBarColour.h"

#include <QColor>
#include <QGuiApplication>
#include <QWidget>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <dwmapi.h>

namespace mirantepages::platform {

namespace {

// DWMWA_CAPTION_COLOR, DWMWA_TEXT_COLOR and DWMWA_COLOR_DEFAULT, which only
// the Windows 11 SDK names. Earlier systems refuse them, without harm.
constexpr DWORD captionColour = 35;
constexpr DWORD textColour = 36;
constexpr COLORREF systemColour = 0xFFFFFFFF;

COLORREF colourRef(const QColor &colour)
{
    return colour.isValid() ? RGB(colour.red(), colour.green(), colour.blue()) : systemColour;
}

} // namespace

void setTitleBarColour(QWidget *window, const QColor &colour, const QColor &text)
{
    // Only the Windows platform has an HWND behind winId(), not the
    // offscreen one of the tests.
    if (QGuiApplication::platformName() != QLatin1String("windows") || !window->testAttribute(Qt::WA_WState_Created))
        return;
    const auto handle = reinterpret_cast<HWND>(window->winId());
    const COLORREF caption = colourRef(colour);
    const COLORREF title = colourRef(colour.isValid() ? text : QColor());
    DwmSetWindowAttribute(handle, captionColour, &caption, sizeof(caption));
    DwmSetWindowAttribute(handle, textColour, &title, sizeof(title));
}

} // namespace mirantepages::platform
