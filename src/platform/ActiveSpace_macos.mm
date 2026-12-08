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

// The windows given to followActiveSpace.
QList<QPointer<QWidget>> &followers()
{
    static QList<QPointer<QWidget>> windows;
    return windows;
}

// Counts the app's activations and deactivations, so that a removal of the
// flag planned at one activation is skipped if the app has changed since.
quint64 activationCount = 0;

void setFollowing(bool on)
{
    followers().removeAll(nullptr);
    for (const QPointer<QWidget> &widget : std::as_const(followers())) {
        NSWindow *window = nativeWindow(widget);
        if (!window || (window.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces))
            continue;
        if (on)
            window.collectionBehavior |= NSWindowCollectionBehaviorMoveToActiveSpace;
        else
            window.collectionBehavior &= ~NSWindowCollectionBehaviorMoveToActiveSpace;
    }
}

void observeActivation()
{
    static bool observing = false;
    if (observing)
        return;
    observing = true;
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    [center addObserverForName:NSApplicationDidResignActiveNotification
                        object:nil
                         queue:nil
                    usingBlock:^(NSNotification *) {
                        ++activationCount;
                        setFollowing(true);
                    }];
    [center addObserverForName:NSApplicationDidBecomeActiveNotification
                        object:nil
                         queue:nil
                    usingBlock:^(NSNotification *) {
                        // macOS may still be moving the window when the app
                        // becomes active, so the flag stays a moment longer.
                        const quint64 current = ++activationCount;
                        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC),
                                       dispatch_get_main_queue(), ^{
                                           if (activationCount == current)
                                               setFollowing(false);
                                       });
                    }];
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

void followActiveSpace(QWidget *widget)
{
    // AppKit moves a window with MoveToActiveSpace to the current Space when
    // the app is activated. Such a window cannot be moved to another Space by
    // the user: macOS brings it back to the active one. So the flag is set
    // only while the app is in the background, and removed once it is in
    // front again. Activation happens after the call that asks for it, so
    // the flag cannot be set by the calls that bring the app to the front.
    if (!widget || followers().contains(widget))
        return;
    followers().append(widget);
    observeActivation();
    if (!NSApp.isActive)
        setFollowing(true);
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
