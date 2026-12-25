// The macOS part of TitleBarColour.h. Built with ARC.
#include "platform/TitleBarColour.h"

#include <QColor>
#include <QGuiApplication>
#include <QWidget>

#import <AppKit/AppKit.h>

namespace mirantepages::platform {

void setTitleBarColour(QWidget *window, const QColor &colour, const QColor &text)
{
    // Only the Cocoa platform has an NSView behind winId(), not the
    // offscreen one of the tests.
    if (QGuiApplication::platformName() != QLatin1String("cocoa") || !window->testAttribute(Qt::WA_WState_Created))
        return;
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(window->winId());
    NSWindow *native = view.window;
    if (!native)
        return;
    // A transparent title bar shows the window's background, which Qt's
    // content covers everywhere else.
    const bool coloured = colour.isValid();
    native.titlebarAppearsTransparent = coloured;
    native.backgroundColor = coloured
        ? [NSColor colorWithSRGBRed:colour.redF() green:colour.greenF() blue:colour.blueF() alpha:1.0]
        : NSColor.windowBackgroundColor;
    // The title's colour follows the appearance. Only the title bar gets one:
    // on the window it would reach the controls that Qt draws.
    NSView *titleBar = [native standardWindowButton:NSWindowCloseButton].superview;
    titleBar.appearance = coloured
        ? [NSAppearance appearanceNamed:text.lightnessF() > 0.5f ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]
        : nil;
}

} // namespace mirantepages::platform
