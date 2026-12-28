// Adapted from mirante-core src/platform/TrayMac.mm.
// The macOS part of Tray: a native NSStatusItem. Built with ARC. See Tray.h.
#include "platform/Tray.h"

#include "platform/DockClicks.h"
#include "platform/DockPins.h"

#include <QAction>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QMenu>
#include <QPointer>
#include <QVariantMap>

#import <AppKit/AppKit.h>

#include <functional>

// Rebuilds the native menu from the QMenu each time it opens, so it follows the
// actions' text and enabled state.
@interface MpTrayMenuDelegate : NSObject <NSMenuDelegate>
- (instancetype)initWithMenu:(QMenu *)menu;
@end

@implementation MpTrayMenuDelegate {
    QPointer<QMenu> _menu;
}

- (instancetype)initWithMenu:(QMenu *)menu
{
    if ((self = [super init]))
        _menu = menu;
    return self;
}

- (void)menuNeedsUpdate:(NSMenu *)nsMenu
{
    [nsMenu removeAllItems];
    if (!_menu)
        return;
    const QList<QAction *> actions = _menu->actions();
    for (qsizetype i = 0; i < actions.size(); ++i) {
        QAction *action = actions[i];
        if (!action->isVisible())
            continue;
        if (action->isSeparator()) {
            [nsMenu addItem:[NSMenuItem separatorItem]];
            continue;
        }
        // Native menus have no mnemonics.
        const QString title = QString(action->text()).remove(QLatin1Char('&'));
        NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:title.toNSString()
                                                      action:@selector(itemClicked:)
                                               keyEquivalent:@""];
        item.target = self;
        item.tag = i;
        item.enabled = action->isEnabled();
        [nsMenu addItem:item];
    }
}

- (void)itemClicked:(NSMenuItem *)item
{
    if (!_menu)
        return;
    const QList<QAction *> actions = _menu->actions();
    if (item.tag < 0 || item.tag >= actions.size())
        return;
    // Run the action after the menu has finished tracking.
    QMetaObject::invokeMethod(actions[item.tag], &QAction::trigger, Qt::QueuedConnection);
}

@end

// The status item's button action. A left click calls onLeftClick; a right
// click or a Control-click opens the menu.
@interface MpTrayClickHandler : NSObject
- (instancetype)initWithItem:(NSStatusItem *)item
                        menu:(NSMenu *)menu
                 onLeftClick:(std::function<void()>)onLeftClick;
- (void)clicked:(id)sender;
@end

@implementation MpTrayClickHandler {
    __weak NSStatusItem *_item;
    NSMenu *_menu;
    std::function<void()> _onLeftClick;
}

- (instancetype)initWithItem:(NSStatusItem *)item
                        menu:(NSMenu *)menu
                 onLeftClick:(std::function<void()>)onLeftClick
{
    if ((self = [super init])) {
        _item = item;
        _menu = menu;
        _onLeftClick = std::move(onLeftClick);
    }
    return self;
}

- (void)clicked:(id)sender
{
    NSEvent *event = NSApp.currentEvent;
    const bool menuClick = event.type == NSEventTypeRightMouseUp || event.type == NSEventTypeRightMouseDown
                           || (event.modifierFlags & NSEventModifierFlagControl);
    if (!menuClick) {
        _onLeftClick();
        return;
    }
    NSStatusItem *item = _item;
    if (!item)
        return;
    // A status item with a menu opens it on every click, so the menu is set
    // only while it is shown. performClick: returns once the menu closes.
    item.menu = _menu;
    [item.button performClick:nil];
    item.menu = nil;
}

@end

@interface MpReopenHandler : NSObject
- (instancetype)initWithCallback:(std::function<void()>)callback;
- (void)handleReopen:(NSAppleEventDescriptor *)event withReplyEvent:(NSAppleEventDescriptor *)reply;
@end

@implementation MpReopenHandler {
    std::function<void()> _callback;
}

- (instancetype)initWithCallback:(std::function<void()>)callback
{
    if ((self = [super init]))
        _callback = std::move(callback);
    return self;
}

- (void)handleReopen:(NSAppleEventDescriptor *)event withReplyEvent:(NSAppleEventDescriptor *)reply
{
    _callback();
}

@end

namespace {

// A template image: macOS uses only its alpha and draws it in the menu bar's
// colour.
NSImage *toTemplateImage(const QIcon &icon)
{
    const NSSize size = NSMakeSize(18, 18);
    NSImage *image = [[NSImage alloc] initWithSize:size];
    for (const qreal scale : {1.0, 2.0}) {
        const QImage qimage = icon.pixmap(QSize(18, 18), scale).toImage();
        CGImageRef cgImage = qimage.toCGImage();
        if (!cgImage)
            continue;
        NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:cgImage];
        CGImageRelease(cgImage);
        rep.size = size;
        [image addRepresentation:rep];
    }
    [image setTemplate:YES];    // "template" is a C++ keyword
    return image;
}

} // namespace

namespace mirantepages::platform {

struct Tray::Private
{
    NSStatusItem *item = nil;
    NSMenu *menu = nil;
    MpTrayMenuDelegate *delegate = nil;
    MpTrayClickHandler *clickHandler = nil;
    MpReopenHandler *reopenHandler = nil;
    id hideObserver = nil;
    id unhideObserver = nil;
    id activeObserver = nil;
    id resignObserver = nil;
    CFRunLoopObserverRef waitObserver = nullptr;
    NSString *toolTip = nil;
    DockClicks dockClicks;
    // The last state asked for, which a delayed change checks it still applies.
    bool dockIconVisible = true;

    // While the app is hidden the status item has no tooltip: AppKit unhides
    // the app to show one, so resting the pointer on the icon would bring the
    // window back. See docs/external-bugs.md.
    void updateToolTip(bool hidden) { item.button.toolTip = hidden ? nil : toolTip; }
};

namespace {

// Turns a property list value from CFPreferences into a QVariant. Other types,
// such as data and dates, become an invalid QVariant.
QVariant toVariant(id value)
{
    if ([value isKindOfClass:NSString.class])
        return QString::fromNSString(value);
    if ([value isKindOfClass:NSNumber.class])
        return QVariant::fromValue<qlonglong>([value longLongValue]);
    if ([value isKindOfClass:NSArray.class]) {
        QVariantList list;
        for (id item in (NSArray *)value)
            list << toVariant(item);
        return list;
    }
    if ([value isKindOfClass:NSDictionary.class]) {
        QVariantMap map;
        NSDictionary *dictionary = value;
        for (id key in dictionary) {
            if ([key isKindOfClass:NSString.class])
                map.insert(QString::fromNSString(key), toVariant(dictionary[key]));
        }
        return map;
    }
    return {};
}

// Whether the user keeps the app in the Dock. Read each time, so a change made
// since the app started counts.
bool keptInDock()
{
    NSBundle *bundle = NSBundle.mainBundle;
    if (!bundle.bundleIdentifier || !bundle.bundlePath)
        return false;
    CFPreferencesAppSynchronize(CFSTR("com.apple.dock"));
    id apps = CFBridgingRelease(CFPreferencesCopyAppValue(CFSTR("persistent-apps"), CFSTR("com.apple.dock")));
    return mirantepages::platform::dockKeepsApp(toVariant(apps).toList(),
                                                QString::fromNSString(bundle.bundleIdentifier),
                                                QString::fromNSString(bundle.bundlePath));
}

void activateApp()
{
    if (@available(macOS 14, *))
        [NSApp activate];
    else
        [NSApp activateIgnoringOtherApps:YES];
}

void showInDock()
{
    const bool wasAccessory = NSApp.activationPolicy != NSApplicationActivationPolicyRegular;
    const bool wasHidden = NSApp.isHidden;
    if (wasAccessory)
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    if (wasHidden)
        [NSApp unhide:nil];
    // An app that was an accessory or hidden does not come to the front by
    // itself.
    if (wasAccessory || wasHidden)
        activateApp();
}

void hideFromDock()
{
    // A kept app stays in the Dock with its dot, hidden as Command-H hides it.
    // Otherwise it becomes an accessory, which has no Dock icon and no menu
    // bar, like a menu bar app.
    if (keptInDock())
        [NSApp hide:nil];
    else if (NSApp.activationPolicy != NSApplicationActivationPolicyAccessory)
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
}

} // namespace

bool Tray::reportsDockClicks() { return true; }

bool Tray::isAvailable()
{
    // The offscreen platform used by the tests has no menu bar.
    return QGuiApplication::platformName() == QLatin1String("cocoa");
}

Tray::Tray(const QIcon &icon, const QIcon &monochromeIcon, const QString &toolTip, QMenu *menu,
           QObject *parent)
    : QObject(parent)
    , d(std::make_unique<Private>())
{
    Q_UNUSED(icon);
    d->delegate = [[MpTrayMenuDelegate alloc] initWithMenu:menu];
    d->menu = [[NSMenu alloc] init];
    d->menu.autoenablesItems = NO;
    d->menu.delegate = d->delegate;

    d->item = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    d->item.button.image = toTemplateImage(monochromeIcon);
    d->toolTip = toolTip.toNSString();
    d->updateToolTip(NSApp.isHidden);
    QPointer<Tray> tray(this);
    d->clickHandler = [[MpTrayClickHandler alloc] initWithItem:d->item
                                                               menu:d->menu
                                                        onLeftClick:[tray] {
                                                            // Toggle once AppKit has handled the click.
                                                            if (tray)
                                                                QMetaObject::invokeMethod(
                                                                    tray.data(), [tray] { emit tray->triggered(); },
                                                                    Qt::QueuedConnection);
                                                        }];
    d->item.button.target = d->clickHandler;
    d->item.button.action = @selector(clicked:);
    [d->item.button sendActionOn:NSEventMaskLeftMouseUp | NSEventMaskRightMouseUp];

    // A Dock click makes the app active, then sends the reopen event. That
    // event can come before macOS tells the app that it is active, when
    // NSApp.isActive is already YES, so only the notices count (decision 0112).
    if (NSApp.isActive)
        d->dockClicks.cameToFront();
    d->activeObserver = [NSNotificationCenter.defaultCenter
        addObserverForName:NSApplicationDidBecomeActiveNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *) {
                    if (tray)
                        tray->d->dockClicks.cameToFront();
                }];
    d->resignObserver = [NSNotificationCenter.defaultCenter
        addObserverForName:NSApplicationDidResignActiveNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *) {
                    if (tray)
                        tray->d->dockClicks.leftFront();
                }];
    // The tray removes the observer before it goes, so the block can use it.
    Private *state = d.get();
    d->waitObserver = CFRunLoopObserverCreateWithHandler(
        kCFAllocatorDefault, kCFRunLoopBeforeWaiting | kCFRunLoopAfterWaiting, true, 0,
        ^(CFRunLoopObserverRef, CFRunLoopActivity activity) {
            if (activity == kCFRunLoopBeforeWaiting)
                state->dockClicks.waitStarted(NSProcessInfo.processInfo.systemUptime);
            else
                state->dockClicks.waitEnded(NSProcessInfo.processInfo.systemUptime);
        });
    CFRunLoopAddObserver(CFRunLoopGetMain(), d->waitObserver, kCFRunLoopCommonModes);

    MpReopenHandler *handler = [[MpReopenHandler alloc] initWithCallback:[this] {
        if (d->dockClicks.clickIsInFront())
            emit dockClickedInFront();
        else
            emit reopened();
    }];
    d->reopenHandler = handler;
    // AppKit installs its own reopen handler while launching, so replace it
    // afterwards. The tray is made before the event loop starts.
    __block id observer = [NSNotificationCenter.defaultCenter
        addObserverForName:NSApplicationDidFinishLaunchingNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *) {
                    [NSNotificationCenter.defaultCenter removeObserver:observer];
                    [NSAppleEventManager.sharedAppleEventManager
                        setEventHandler:handler
                            andSelector:@selector(handleReopen:withReplyEvent:)
                          forEventClass:kCoreEventClass
                             andEventID:kAEReopenApplication];
                }];

    d->hideObserver = [NSNotificationCenter.defaultCenter
        addObserverForName:NSApplicationWillHideNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *) {
                    if (tray) {
                        tray->d->dockClicks.leftFront();
                        tray->d->updateToolTip(true);
                    }
                }];

    // Hidden in the Dock, the app is shown again by Command-Tab, which sends
    // no reopen event, or by the Dock. Either brings the window back.
    d->unhideObserver = [NSNotificationCenter.defaultCenter
        addObserverForName:NSApplicationDidUnhideNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *) {
                    if (tray) {
                        tray->d->dockClicks.cameToFront();
                        tray->d->updateToolTip(false);
                    }
                    if (tray && !tray->d->dockIconVisible)
                        QMetaObject::invokeMethod(
                            tray.data(), [tray] { emit tray->reopened(); }, Qt::QueuedConnection);
                }];
}

Tray::~Tray()
{
    [NSNotificationCenter.defaultCenter removeObserver:d->hideObserver];
    [NSNotificationCenter.defaultCenter removeObserver:d->unhideObserver];
    [NSNotificationCenter.defaultCenter removeObserver:d->activeObserver];
    [NSNotificationCenter.defaultCenter removeObserver:d->resignObserver];
    CFRunLoopObserverInvalidate(d->waitObserver);
    CFRelease(d->waitObserver);
    [NSAppleEventManager.sharedAppleEventManager removeEventHandlerForEventClass:kCoreEventClass
                                                                      andEventID:kAEReopenApplication];
    [NSStatusBar.systemStatusBar removeStatusItem:d->item];
}

void Tray::setToolTip(const QString &toolTip)
{
    d->toolTip = toolTip.toNSString();
    d->updateToolTip(NSApp.isHidden);
}

void Tray::setDockIconVisible(bool visible)
{
    d->dockIconVisible = visible;
    if (visible) {
        showInDock();
        return;
    }
    // On macOS 27, becoming an accessory while AppKit handles the window's
    // close button changes NSApp.activationPolicy but leaves the Dock icon. The
    // same change made once that event is handled removes it.
    QPointer<Tray> tray(this);
    dispatch_async(dispatch_get_main_queue(), ^{
        if (tray && !tray->d->dockIconVisible)
            hideFromDock();
    });
}

} // namespace mirantepages::platform
