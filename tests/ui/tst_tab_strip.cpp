// Tests TabStrip on its own: item and temporary ids, the Keep button on the
// side opposite the close button, the close button and middle click, the
// context menu signal, a double-click that asks for an edit, links dropped or pasted, with the index they go to,
// and drags with the mouse: a reorder reported once when the tab is let go,
// and a drag out of the strip that takes the pressed tab's item, or the
// selected tabs' items. Ctrl+click and Shift+click select several tabs. The
// separator's gap before the first temporary tab after an item. The wheel,
// and a sideways swipe on a touchpad, scroll the tabs sideways.
#include "ui/AppStyle.h"
#include "ui/TabStrip.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QProxyStyle>
#include <QSignalSpy>
#include <QStyle>
#include <QStyleFactory>
#include <QTest>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <memory>

using namespace mirantepages;

namespace {

const QString first = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString second = QStringLiteral("e0000000-0000-4000-8000-000000000002");

QTabBar::ButtonPosition closeSide(const QTabBar &bar)
{
    return static_cast<QTabBar::ButtonPosition>(
        bar.style()->styleHint(QStyle::SH_TabBar_CloseButtonPosition, nullptr, &bar));
}

QTabBar::ButtonPosition keepSide(const QTabBar &bar)
{
    return closeSide(bar) == QTabBar::LeftSide ? QTabBar::RightSide : QTabBar::LeftSide;
}

// Sends a drop of data at pos, as a drag from another program would.
bool drop(TabStrip &strip, const QMimeData &data, const QPoint &pos)
{
    QDragEnterEvent enter(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&strip, &enter);
    if (!enter.isAccepted())
        return false;
    QDropEvent dropEvent(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&strip, &dropEvent);
    return dropEvent.isAccepted();
}

void sendMouse(QWidget *widget, QEvent::Type type, const QPoint &pos, Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, QPointF(pos), QPointF(widget->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(widget, &event);
}

void press(QWidget *widget, const QPoint &pos)
{
    sendMouse(widget, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
}

// Moves with the left button held from one point to another, two pixels at
// a time, as a hand does.
void moveTo(QWidget *widget, const QPoint &from, const QPoint &to)
{
    const int steps = std::max(1, (to - from).manhattanLength() / 2);
    for (int i = 1; i <= steps; ++i)
        sendMouse(widget, QEvent::MouseMove, from + (to - from) * i / steps, Qt::NoButton, Qt::LeftButton);
}

// Presses on the tab id and moves along the strip until QTabBar has moved it
// to index, without letting go. Returns where the mouse is.
QPoint dragUntil(TabStrip &strip, const QString &id, int index)
{
    QPoint pos = strip.tabRect(strip.indexOfItem(id)).center();
    const QPoint step(index > strip.indexOfItem(id) ? 2 : -2, 0);
    press(&strip, pos);
    for (int i = 0; i < 1000 && strip.indexOfItem(id) != index; ++i) {
        pos += step;
        sendMouse(&strip, QEvent::MouseMove, pos, Qt::NoButton, Qt::LeftButton);
    }
    return pos;
}

void release(QWidget *widget, const QPoint &pos)
{
    sendMouse(widget, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
}

// A left click on the tab at index, with modifiers held.
void click(TabStrip &strip, int index, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const QPoint pos = strip.tabRect(index).center();
    const QPointF global(strip.mapToGlobal(pos));
    QMouseEvent down(QEvent::MouseButtonPress, QPointF(pos), global, Qt::LeftButton, Qt::LeftButton, modifiers);
    QApplication::sendEvent(&strip, &down);
    QMouseEvent up(QEvent::MouseButtonRelease, QPointF(pos), global, Qt::LeftButton, Qt::NoButton, modifiers);
    QApplication::sendEvent(&strip, &up);
}

QStringList order(const TabStrip &strip)
{
    QStringList ids;
    for (int i = 0; i < strip.count(); ++i)
        ids << strip.itemAt(i);
    return ids;
}

// Records the item drags out of the strip instead of running them.
class RecordingStrip : public TabStrip {
public:
    QStringList started;
    using TabStrip::tabSizeHint;

protected:
    void startItemDrag(const QStringList &ids) override { started << ids.join(QLatin1Char(',')); }
};

// Fusion, with the answer the macOS style gives about the wheel over tabs, so
// that every system tests it.
class NoWheelStyle : public QProxyStyle {
public:
    NoWheelStyle() : QProxyStyle(QStringLiteral("fusion")) {}
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *returnData) const override
    {
        return hint == SH_TabBar_AllowWheelScrolling ? 0 : QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

} // namespace

class TestTabStrip : public QObject {
    Q_OBJECT

    std::unique_ptr<RecordingStrip> strip;
    QString temporary;

    // What a mouse sends for a double-click: a press and a release, then a
    // double-click event in place of the second press, and its release.
    // QTest::mouseDClick sends the double-click event alone.
    void doubleClick(Qt::KeyboardModifiers modifiers, const QPoint &pos)
    {
        QTest::mouseClick(strip.get(), Qt::LeftButton, modifiers, pos);
        QTest::mouseDClick(strip.get(), Qt::LeftButton, modifiers, pos);
        QTest::mouseRelease(strip.get(), Qt::LeftButton, modifiers, pos);
    }

private slots:
    // Two items, then a temporary tab.
    void init()
    {
        strip = std::make_unique<RecordingStrip>();
        strip->addTab(QStringLiteral("First"));
        strip->setTabData(0, first);
        strip->addTab(QStringLiteral("Second"));
        strip->setTabData(1, second);
        temporary = TabStrip::temporaryId();
        strip->addTab(QStringLiteral("Temporary"));
        strip->setTabData(2, temporary);
        strip->resize(600, 30);
    }

    void cleanup() { strip.reset(); }

    // The wheel scrolls a strip too narrow for its tabs by a tab a notch,
    // down for the tabs after, and leaves the current tab as it is. A strip
    // whose tabs all show does not move.
    void wheelScrollsSideways()
    {
        const auto turn = [this](int dy, int dx = 0) {
            const QPoint pos(strip->width() / 2, strip->height() / 2);
            QWheelEvent event(QPointF(pos), QPointF(strip->mapToGlobal(pos)), QPoint(), QPoint(dx, dy), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(strip.get(), &event);
        };
        strip->show();
        QVERIFY(QTest::qWaitForWindowExposed(strip.get()));
        const int startX = strip->tabRect(0).x();
        turn(-120);
        QCOMPARE(strip->tabRect(0).x(), startX);   // every tab shows
        QCOMPARE(strip->currentIndex(), 0);

        for (int i = 0; i < 20; ++i) {
            strip->addTab(QStringLiteral("More tab %1").arg(i));
            strip->setTabData(strip->count() - 1, TabStrip::temporaryId());
        }
        strip->resize(300, 30);
        strip->setCurrentIndex(0);
        QApplication::processEvents();
        const int before = strip->tabRect(0).x();
        turn(-60);
        QCOMPARE(strip->tabRect(0).x(), before);   // half a notch waits
        turn(-60);
        const int after = strip->tabRect(0).x();
        QVERIFY(after < before);
        turn(-120);
        const int further = strip->tabRect(0).x();
        QVERIFY(further < after);
        QCOMPARE(strip->currentIndex(), 0);

        // Up, and a sideways wheel to the left, scroll back, as far as the
        // first tab. The scroll buttons' steps differ by direction, so only
        // the direction is checked.
        turn(120);
        QVERIFY(strip->tabRect(0).x() > further);
        for (int i = 0; i < 5; ++i)
            turn(0, 120);
        QCOMPARE(strip->tabRect(0).x(), before);
        QCOMPARE(strip->currentIndex(), 0);
    }

    void sidewaysSwipeScrolls_data()
    {
        QTest::addColumn<QString>("base");
        QTest::addColumn<bool>("pixelScroll");
        for (const char *base : {"fusion", "macos", "no wheel"}) {
            QTest::addRow("%s, touchpad", base) << QString::fromLatin1(base) << true;
            // Pixels from a device that does not say it sends them: QTabBar
            // would take the swipe for a wheel, and change the current tab.
            QTest::addRow("%s, plain device", base) << QString::fromLatin1(base) << false;
        }
    }

    // A sideways swipe on a touchpad scrolls the tabs, under AppStyle on each
    // system's style, and leaves the current tab as it is.
    void sidewaysSwipeScrolls()
    {
        QFETCH(QString, base);
        QFETCH(bool, pixelScroll);
        QStyle *baseStyle = base == QLatin1String("no wheel") ? new NoWheelStyle : QStyleFactory::create(base);
        if (!baseStyle)
            QSKIP("This system does not have the style.");
        AppStyle style;
        style.setBaseStyle(baseStyle);

        QInputDevice::Capabilities capabilities = QInputDevice::Capability::Position | QInputDevice::Capability::Scroll;
        capabilities.setFlag(QInputDevice::Capability::PixelScroll, pixelScroll);
        const QPointingDevice touchpad(QStringLiteral("touchpad"), 1, QInputDevice::DeviceType::TouchPad,
                                       QPointingDevice::PointerType::Finger, capabilities, 2, 3);
        const auto send = [&](int pixels, Qt::ScrollPhase phase) {
            const QPoint pos(strip->width() / 2, strip->height() / 2);
            // The macOS plugin sends an angle of twice the pixels.
            QWheelEvent event(QPointF(pos), QPointF(strip->mapToGlobal(pos)), QPoint(pixels, 0), QPoint(2 * pixels, 0),
                              Qt::NoButton, Qt::NoModifier, phase, false, Qt::MouseEventSynthesizedBySystem, &touchpad);
            QApplication::sendEvent(strip.get(), &event);
        };
        const auto swipe = [&](int pixels) {
            send(0, Qt::ScrollBegin);
            for (int i = 0; i < 20; ++i)
                send(pixels / 20, Qt::ScrollUpdate);
            send(0, Qt::ScrollEnd);
        };

        for (int i = 0; i < 20; ++i) {
            strip->addTab(QStringLiteral("More tab %1").arg(i));
            strip->setTabData(strip->count() - 1, TabStrip::temporaryId());
        }
        strip->setStyle(&style);
        strip->resize(300, 30);
        strip->setCurrentIndex(1);
        strip->show();
        QVERIFY(QTest::qWaitForWindowExposed(strip.get()));

        const int before = strip->tabRect(0).x();
        swipe(-200);
        QVERIFY(strip->tabRect(0).x() < before);
        QCOMPARE(strip->currentIndex(), 1);
        swipe(1000);
        QCOMPARE(strip->tabRect(0).x(), before);
        QCOMPARE(strip->currentIndex(), 1);
        // Where a swipe scrolls by the notch, two swipes of less than one do
        // not add up.
        if (!pixelScroll || base != QLatin1String("fusion")) {
            swipe(-40);
            swipe(-40);
            QCOMPARE(strip->tabRect(0).x(), before);
        }
        strip.reset();   // before its style
    }

    void ids()
    {
        QCOMPARE(strip->itemAt(0), first);
        QCOMPARE(strip->indexOfItem(second), 1);
        QCOMPARE(strip->indexOfItem(temporary), 2);
        QCOMPARE(strip->indexOfItem(QStringLiteral("nope")), -1);
        QCOMPARE(strip->indexOfItem(QString()), -1);
        QCOMPARE(strip->itemAt(7), QString());
        QVERIFY(!strip->isTemporary(0));
        QVERIFY(strip->isTemporary(2));
        QVERIFY(TabStrip::isTemporaryId(temporary));
        QVERIFY(!TabStrip::isTemporaryId(first));
        const QString next = TabStrip::temporaryId();
        QVERIFY(TabStrip::isTemporaryId(next));
        QVERIFY(next != temporary);
        QVERIFY(next.startsWith(QStringLiteral("temporary:")));
    }

    // No close button: an item is removed from the sidebar only.
    void movableAndNotClosable()
    {
        QVERIFY(strip->isMovable());
        QVERIFY(!strip->tabsClosable());
        QVERIFY(strip->acceptDrops());
        // A click gives it focus, for Ctrl+V.
        QVERIFY(strip->focusPolicy() & Qt::ClickFocus);
    }

    // QTabBar moves the tabs during the drag and reports each tab passed;
    // the strip reports the dragged tab once, when it is let go.
    void dragReportsOnceWhenLetGo()
    {
        strip->show();
        QSignalSpy moved(strip.get(), &QTabBar::tabMoved);
        QSignalSpy dragged(strip.get(), &TabStrip::tabDragged);
        const QPoint to = dragUntil(*strip, first, 2);
        QCOMPARE(order(*strip), (QStringList{second, temporary, first}));
        QCOMPARE(moved.count(), 2);
        QCOMPARE(dragged.count(), 0);
        release(strip.get(), to);
        QCOMPARE(dragged.count(), 1);
        QCOMPARE(dragged.at(0).at(0).toString(), first);
        QCOMPARE(order(*strip), (QStringList{second, temporary, first}));

        // A drag that ends where it began reports nothing.
        const QPoint start = strip->tabRect(1).center();
        press(strip.get(), start);
        moveTo(strip.get(), start, start + QPoint(12, 0));
        moveTo(strip.get(), start + QPoint(12, 0), start);
        release(strip.get(), start);
        QCOMPARE(dragged.count(), 1);
        QCOMPARE(order(*strip), (QStringList{second, temporary, first}));
        QVERIFY(strip->started.isEmpty());
    }

    // After passing a tab, the tab dragged out is still the one pressed, and
    // the tab passed goes back.
    void dragOutTakesThePressedItem()
    {
        strip->show();
        QSignalSpy dragged(strip.get(), &TabStrip::tabDragged);
        const QPoint along = dragUntil(*strip, first, 1);
        QCOMPARE(order(*strip), (QStringList{second, first, temporary}));
        const QPoint out(along.x(), strip->height() + 60);
        moveTo(strip.get(), along, out);
        QCOMPARE(strip->started, QStringList{first});
        QCOMPARE(order(*strip), (QStringList{first, second, temporary}));
        release(strip.get(), out);
        QCOMPARE(dragged.count(), 0);
        QCOMPARE(strip->started.size(), 1);

        // A temporary tab stays in the strip.
        const QPoint temporaryAt = strip->tabRect(2).center();
        const QPoint below(temporaryAt.x(), strip->height() + 60);
        press(strip.get(), temporaryAt);
        moveTo(strip.get(), temporaryAt, below);
        release(strip.get(), below);
        QCOMPARE(strip->started.size(), 1);
        QCOMPARE(order(*strip), (QStringList{first, second, temporary}));
    }

    // Ctrl+click adds a tab and makes it current, or takes it out again;
    // Shift+click selects from the last tab clicked. Any other change of the
    // current tab selects it alone.
    void selection()
    {
        strip->show();
        QSignalSpy changed(strip.get(), &TabStrip::selectionChanged);
        QCOMPARE(strip->selectedIds(), QStringList{first});
        click(*strip, 2, Qt::ControlModifier);
        QCOMPARE(strip->currentIndex(), 2);
        QCOMPARE(strip->selectedIds(), (QStringList{first, temporary}));
        QVERIFY(strip->isSelected(0));
        QVERIFY(!strip->isSelected(1));
        QVERIFY(changed.count() > 0);

        // Out again: the current tab passes to the nearest selected one.
        click(*strip, 2, Qt::ControlModifier);
        QCOMPARE(strip->selectedIds(), QStringList{first});
        QCOMPARE(strip->currentIndex(), 0);
        // The last selected tab stays.
        click(*strip, 0, Qt::ControlModifier);
        QCOMPARE(strip->selectedIds(), QStringList{first});

        // Shift selects from the anchor, the first tab, to the one clicked.
        click(*strip, 2, Qt::ShiftModifier);
        QCOMPARE(strip->selectedIds(), (QStringList{first, second, temporary}));
        QCOMPARE(strip->currentIndex(), 2);
        click(*strip, 1, Qt::ShiftModifier);
        QCOMPARE(strip->selectedIds(), (QStringList{first, second}));

        // A plain click on a selected tab selects it alone once let go.
        click(*strip, 0);
        QCOMPARE(strip->selectedIds(), QStringList{first});
        QCOMPARE(strip->currentIndex(), 0);

        strip->setSelectedIds({second, QStringLiteral("nope")});
        QCOMPARE(strip->selectedIds(), (QStringList{first, second}));
        strip->setCurrentIndex(2);
        QCOMPARE(strip->selectedIds(), QStringList{temporary});
    }

    // The selected items leave the strip together, in tab order, whichever
    // of them is pressed; temporary tabs stay. The selection stays too.
    void dragOutTakesTheSelectedItems()
    {
        strip->show();
        strip->setSelectedIds({second, temporary});
        QCOMPARE(strip->selectedIds(), (QStringList{first, second, temporary}));
        const QPoint at = strip->tabRect(1).center();
        const QPoint out(at.x(), strip->height() + 60);
        press(strip.get(), at);
        QCOMPARE(strip->selectedIds(), (QStringList{first, second, temporary}));
        moveTo(strip.get(), at, out);
        release(strip.get(), out);
        QCOMPARE(strip->started, QStringList{first + QLatin1Char(',') + second});
        QCOMPARE(strip->selectedIds(), (QStringList{first, second, temporary}));
    }

    void keepButton()
    {
        QSignalSpy keep(strip.get(), &TabStrip::keepRequested);
        strip->setKeepButton(2, true);
        auto *button = qobject_cast<QToolButton *>(strip->tabButton(2, keepSide(*strip)));
        QVERIFY(button);
        QCOMPARE(button->objectName(), QStringLiteral("keepButton"));
        QVERIFY(!button->icon().isNull());
        QCOMPARE(button->toolTip(), QStringLiteral("Keep"));
        // No close button on the other side.
        QCOMPARE(strip->tabButton(2, closeSide(*strip)), nullptr);
        // Shown twice: the same button.
        strip->setKeepButton(2, true);
        QCOMPARE(strip->tabButton(2, keepSide(*strip)), button);

        button->click();
        QCOMPARE(keep.count(), 1);
        QCOMPARE(keep.at(0).at(0).toInt(), 2);
        // It follows its tab.
        strip->moveTab(2, 0);
        button->click();
        QCOMPARE(keep.at(1).at(0).toInt(), 0);

        strip->setKeepButton(0, false);
        QCOMPARE(strip->tabButton(0, keepSide(*strip)), nullptr);
        // Out of range: nothing.
        strip->setKeepButton(9, true);
    }

    // The first temporary tab after an item is wider by the separator's gap,
    // and the tabs are measured again as the separator moves.
    void separator()
    {
        const QString other = TabStrip::temporaryId();
        strip->addTab(QStringLiteral("Temporary"));
        strip->setTabData(3, other);
        strip->setKeepButton(2, true);
        strip->setKeepButton(3, true);
        QVERIFY(!strip->startsTemporaryTabs(0));
        QVERIFY(!strip->startsTemporaryTabs(1));
        QVERIFY(strip->startsTemporaryTabs(2));
        QVERIFY(!strip->startsTemporaryTabs(3));
        QVERIFY(!strip->startsTemporaryTabs(9));
        QCOMPARE(strip->tabRect(2).width(), strip->tabSizeHint(2).width());
        QCOMPARE(strip->tabRect(2).width() - strip->tabRect(3).width(), TabStrip::separatorGap);

        // Kept: the tab becomes an item's, and the next one has the gap.
        const int width = strip->tabRect(3).width();
        const QString kept = QStringLiteral("e0000000-0000-4000-8000-000000000003");
        strip->setTabData(2, kept);
        strip->setKeepButton(2, false);
        QVERIFY(strip->startsTemporaryTabs(3));
        QCOMPARE(strip->tabRect(3).width(), width + TabStrip::separatorGap);
        QCOMPARE(strip->tabRect(2).width(), strip->tabSizeHint(2).width());

        // A temporary tab first, before any item, has no separator.
        strip->moveTab(3, 0);
        strip->updateSeparator();
        for (int i = 0; i < strip->count(); ++i) {
            QVERIFY(!strip->startsTemporaryTabs(i));
            QCOMPARE(strip->tabRect(i).width(), strip->tabSizeHint(i).width());
        }
    }

    void noCloseButtonAndMiddleClick()
    {
        QSignalSpy close(strip.get(), &TabStrip::closeRequested);
        strip->show();
        for (int i = 0; i < strip->count(); ++i)
            QCOMPARE(strip->tabButton(i, closeSide(*strip)), nullptr);

        QTest::mouseClick(strip.get(), Qt::MiddleButton, Qt::NoModifier, strip->tabRect(2).center());
        QCOMPARE(close.count(), 1);
        QCOMPARE(close.at(0).at(0).toInt(), 2);
        // Nothing closes by itself.
        QCOMPARE(strip->count(), 3);
    }

    // A focus tab group's strip: every tab has a close button, which asks to
    // close its tab, and the Keep button stays on the other side.
    void closableHasCloseButtons()
    {
        QSignalSpy close(strip.get(), &TabStrip::closeRequested);
        strip->setKeepButton(2, true);
        strip->setClosable(true);
        QVERIFY(strip->isClosable());
        strip->show();
        for (int i = 0; i < strip->count(); ++i)
            QVERIFY(strip->tabButton(i, closeSide(*strip)));
        QCOMPARE(strip->tabButton(2, keepSide(*strip))->objectName(), QStringLiteral("keepButton"));

        // A tab added later has one too.
        strip->addTab(QStringLiteral("Third"));
        strip->setTabData(3, QStringLiteral("e0000000-0000-4000-8000-000000000003"));
        QVERIFY(strip->tabButton(3, closeSide(*strip)));

        auto *button = qobject_cast<QAbstractButton *>(strip->tabButton(1, closeSide(*strip)));
        QVERIFY(button);
        button->click();
        QCOMPARE(close.count(), 1);
        QCOMPARE(close.at(0).at(0).toInt(), 1);
        // Nothing closes by itself.
        QCOMPARE(strip->count(), 4);

        strip->setClosable(false);
        QVERIFY(!strip->isClosable());
        QCOMPARE(strip->tabButton(0, closeSide(*strip)), nullptr);
    }

    // A plain double-click asks for the tab's edit once, after the button is
    // let go; Ctrl and Shift double-clicks and the empty strip do not.
    void doubleClickAsksForEdit()
    {
        QSignalSpy edit(strip.get(), &TabStrip::editRequested);
        strip->show();
        doubleClick(Qt::NoModifier, strip->tabRect(1).center());
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.at(0).at(0).toInt(), 1);
        QCOMPARE(strip->currentIndex(), 1);

        doubleClick(Qt::ControlModifier, strip->tabRect(0).center());
        doubleClick(Qt::ShiftModifier, strip->tabRect(0).center());
        const QPoint empty(strip->tabRect(2).right() + 40, strip->tabRect(2).center().y());
        doubleClick(Qt::NoModifier, empty);
        QCOMPARE(edit.count(), 1);

        // A single click afterwards asks for nothing.
        QTest::mouseClick(strip.get(), Qt::LeftButton, Qt::NoModifier, strip->tabRect(0).center());
        QCOMPARE(edit.count(), 1);
    }

    void contextMenuSignal()
    {
        QSignalSpy menu(strip.get(), &TabStrip::menuRequested);
        const QPoint onTab = strip->tabRect(1).center();
        QContextMenuEvent onTabEvent(QContextMenuEvent::Mouse, onTab, strip->mapToGlobal(onTab));
        QApplication::sendEvent(strip.get(), &onTabEvent);
        QCOMPARE(menu.count(), 1);
        QCOMPARE(menu.at(0).at(0).toInt(), 1);
        QCOMPARE(menu.at(0).at(1).toPoint(), strip->mapToGlobal(onTab));

        const QPoint empty(strip->tabRect(2).right() + 40, strip->tabRect(2).center().y());
        QContextMenuEvent emptyEvent(QContextMenuEvent::Mouse, empty, strip->mapToGlobal(empty));
        QApplication::sendEvent(strip.get(), &emptyEvent);
        QCOMPARE(menu.count(), 2);
        QCOMPARE(menu.at(1).at(0).toInt(), -1);
    }

    void dropsReportUrlsAndPlace()
    {
        QSignalSpy dropped(strip.get(), &TabStrip::urlsDropped);
        QMimeData links;
        links.setUrls({QUrl(QStringLiteral("https://a.example.com/")), QUrl(QStringLiteral("https://b.example.com/"))});
        // On the left half of the second tab: before it.
        const QRect secondRect = strip->tabRect(1);
        QVERIFY(drop(*strip, links, QPoint(secondRect.left() + 2, secondRect.center().y())));
        QCOMPARE(dropped.count(), 1);
        QCOMPARE(dropped.at(0).at(0).toInt(), 1);
        QCOMPARE(dropped.at(0).at(1).value<QList<QUrl>>(),
                 (QList<QUrl>{QUrl(QStringLiteral("https://a.example.com/")), QUrl(QStringLiteral("https://b.example.com/"))}));
        // On its right half: after it.
        QVERIFY(drop(*strip, links, QPoint(secondRect.right() - 2, secondRect.center().y())));
        QCOMPARE(dropped.at(1).at(0).toInt(), 2);
        // On the empty part: the end.
        QVERIFY(drop(*strip, links, QPoint(strip->tabRect(2).right() + 40, secondRect.center().y())));
        QCOMPARE(dropped.at(2).at(0).toInt(), 3);

        // Plain text that is an address, one per line.
        QMimeData text;
        text.setText(QStringLiteral("https://c.example.com/x\nnot an address\nhttp://d.example.com"));
        QVERIFY(drop(*strip, text, strip->tabRect(0).center()));
        QCOMPARE(dropped.count(), 4);
        QCOMPARE(dropped.at(3).at(1).value<QList<QUrl>>(),
                 (QList<QUrl>{QUrl(QStringLiteral("https://c.example.com/x")), QUrl(QStringLiteral("http://d.example.com"))}));

        // Text without an address, and local files, are refused.
        QMimeData words;
        words.setText(QStringLiteral("just words"));
        QVERIFY(!drop(*strip, words, strip->tabRect(0).center()));
        QMimeData file;
        file.setUrls({QUrl::fromLocalFile(QStringLiteral("/tmp/file.txt"))});
        QVERIFY(!drop(*strip, file, strip->tabRect(0).center()));
        QCOMPARE(dropped.count(), 4);
    }

    void pasteReportsUrlsAfterTheCurrentTab()
    {
        QSignalSpy dropped(strip.get(), &TabStrip::urlsDropped);
        strip->setCurrentIndex(1);
        QApplication::clipboard()->setText(QStringLiteral("https://pasted.example.com/"));
        QTest::keyClick(strip.get(), Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(dropped.count(), 1);
        QCOMPARE(dropped.at(0).at(0).toInt(), 2);
        QCOMPARE(dropped.at(0).at(1).value<QList<QUrl>>(), QList<QUrl>{QUrl(QStringLiteral("https://pasted.example.com/"))});

        // Nothing to paste: no signal.
        QApplication::clipboard()->setText(QStringLiteral("just words"));
        QTest::keyClick(strip.get(), Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(dropped.count(), 1);
    }

    void addressesOfData()
    {
        QCOMPARE(TabStrip::addressesOf(nullptr), QList<QUrl>());
        QMimeData mixed;
        mixed.setUrls({QUrl::fromLocalFile(QStringLiteral("/tmp/file.txt")), QUrl(QStringLiteral("https://a.example.com/"))});
        QCOMPARE(TabStrip::addressesOf(&mixed), QList<QUrl>{QUrl(QStringLiteral("https://a.example.com/"))});
        // Only local files: the text is read instead.
        QMimeData files;
        files.setUrls({QUrl::fromLocalFile(QStringLiteral("/tmp/file.txt"))});
        files.setText(QStringLiteral(" https://b.example.com/x \nmailto:someone"));
        QCOMPARE(TabStrip::addressesOf(&files), QList<QUrl>{QUrl(QStringLiteral("https://b.example.com/x"))});
    }
};

QTEST_MAIN(TestTabStrip)
#include "tst_tab_strip.moc"
