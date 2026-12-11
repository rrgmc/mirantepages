// Adapted from mirante-core src/platform/ActiveSpaceMac.mm.
// The macOS implementation of ActiveSpace.h.
#include "platform/ActiveSpace.h"

#import <AppKit/AppKit.h>

#include <QGuiApplication>
#include <QPointer>
#include <QWidget>

namespace mirantepages::platform {

namespace {

NSWindow *nativeWindow(QWidget *widget)
{
    // Only the Cocoa platform has an NSView behind winId(). Under another
    // platform, such as the offscreen one the tests use, it is not a pointer.
    if (QGuiApplication::platformName() != QLatin1String("cocoa"))
        return nil;
    if (!widget || !widget->testAttribute(Qt::WA_WState_Created))
        return nil;
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(widget->winId());
    return view ? view.window : nil;
}

// Counts the calls to bringToActiveSpace, so that only the latest one
// removes the behaviour.
quint64 bringCount = 0;

// The observer that waits for the app to become active after the latest call.
id activationObserver = nil;

void stopWaitingForActivation()
{
    if (activationObserver) {
        [NSNotificationCenter.defaultCenter removeObserver:activationObserver];
        activationObserver = nil;
    }
}

// Removes MoveToActiveSpace from the window after the delay, unless
// bringToActiveSpace was called again since. guard is taken by value: a block
// captures a C++ reference as a reference, so the delayed block would read the
// caller's variable after it is gone.
void stopMovingLater(QPointer<QWidget> guard, NSWindow *window, quint64 call, double seconds)
{
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(seconds * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
                       if (call != bringCount)
                           return;
                       stopWaitingForActivation();
                       if (guard && nativeWindow(guard) == window)
                           window.collectionBehavior &= ~NSWindowCollectionBehaviorMoveToActiveSpace;
                   });
}

} // namespace

void showOnActiveSpace(const QList<QWidget *> &windows)
{
    // AppKit shows a hidden window on the Space it was on, and activating the
    // app then switches to that Space. With MoveToActiveSpace the window comes
    // to the current Space instead. The flag is removed once the window is on
    // screen, so that later the window stays on its Space like other windows.
    for (QWidget *widget : windows) {
        NSWindow *window = nativeWindow(widget);
        if (!window)
            continue;
        const NSWindowCollectionBehavior before = window.collectionBehavior;
        if (before & (NSWindowCollectionBehaviorMoveToActiveSpace | NSWindowCollectionBehaviorCanJoinAllSpaces))
            continue;
        window.collectionBehavior = before | NSWindowCollectionBehaviorMoveToActiveSpace;
        QPointer<QWidget> guard(widget);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (guard && nativeWindow(guard) == window)
                window.collectionBehavior = before;
        });
    }
}

void bringToActiveSpace(QWidget *widget)
{
    // AppKit moves a window with MoveToActiveSpace to the current Space when
    // the app is activated or the window is ordered front. Such a window
    // cannot be moved to another Space by the user: macOS brings it back to
    // the active one. So the flag is set only for this activation. A hidden
    // window is left to showOnActiveSpace.
    NSWindow *window = nativeWindow(widget);
    if (!window || !window.visible || (window.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces))
        return;
    window.collectionBehavior |= NSWindowCollectionBehaviorMoveToActiveSpace;
    const quint64 call = ++bringCount;
    QPointer<QWidget> guard(widget);
    stopWaitingForActivation();
    if (NSApp.isActive) {
        stopMovingLater(guard, window, call, 0.3);
        return;
    }
    // The app becomes active after the call that asks for it, and macOS may
    // still be moving the window then, so the flag stays a moment longer.
    activationObserver = [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidBecomeActiveNotification
                                                                         object:nil
                                                                          queue:nil
                                                                     usingBlock:^(NSNotification *) {
                                                                         stopWaitingForActivation();
                                                                         stopMovingLater(guard, window, call, 0.3);
                                                                     }];
    // If the app does not become active, the flag goes anyway, so that the
    // window does not stay stuck on the active Space.
    stopMovingLater(guard, window, call, 2.0);
}

void showColourPanelOnActiveSpace()
{
    // The colour picker is shown only while QColorDialog::getColor runs, so
    // the flag can stay on it: it never stays open for the user to move.
    if (QGuiApplication::platformName() != QLatin1String("cocoa"))
        return;
    NSColorPanel *panel = NSColorPanel.sharedColorPanel;
    if (!(panel.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces))
        panel.collectionBehavior |= NSWindowCollectionBehaviorMoveToActiveSpace;
}

} // namespace mirantepages::platform
