#include "ui/TabStrip.h"

#include "ui/DragData.h"
#include "ui/LineIcons.h"
#include "ui/TabBars.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QAtomicInt>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QToolButton>
#include <QWheelEvent>
#include <QKeySequence>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QPointingDevice>
#include <QSet>
#include <QStyle>
#include <QStyleOptionTab>
#include <QToolButton>
#include <QVariant>

#include <cstdlib>

namespace mirantepages {

namespace {

const QString temporaryPrefix = QStringLiteral("temporary:");

// How far above or below the strip a tab is dragged before it leaves it.
constexpr int leaveDistance = 30;

// The fill of a selected tab that is not the current one: the highlight,
// mixed into the window colour, in AppStyle's rounded tab shape.
constexpr qreal selectionStrength = 0.3;
constexpr qreal tabRadius = 5.0;

// The separator before the temporary tabs: a line of the window text's
// colour, fainter than text, a little shorter than the tabs.
constexpr int separatorAlpha = 90;
constexpr int separatorInset = 7;

// A line of text that is an address: it has a scheme and a host, such as
// "https://example.com/a".
QUrl addressOf(const QString &text)
{
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty())
        return {};
    return url;
}

} // namespace

struct TabStrip::Private {
    // The wheel's turn not yet spent on a step, in eighths of a degree.
    int wheelRest = 0;
    // The left button's press on a tab: the tab's id, since QTabBar moves
    // tabs during the drag, and the order of the tabs then.
    QString pressId;
    QStringList pressOrder;
    QPoint pressPos;
    bool dragging = false;   // the press moved: QTabBar is moving the tab
    // A plain press on a tab of a selection of several keeps them, for a
    // drag; let go without a drag, it selects that tab alone.
    bool selectOnRelease = false;
    // The tab double-clicked: its edit is asked for when the button is let
    // go, so that the dialog it opens does not take the release.
    QString editOnRelease;

    // The selected tabs' ids besides the current one, which is always
    // selected, and the tab a Shift+click selects from.
    QSet<QString> selected;
    QString anchor;

    // The tab the separator went left of at the last layout; -1 for none.
    int separatorAt = -1;

    void clearPress()
    {
        pressId.clear();
        pressOrder.clear();
        dragging = false;
        selectOnRelease = false;
        editOnRelease.clear();
    }

    static QStringList order(const TabStrip *strip)
    {
        QStringList ids;
        for (int i = 0; i < strip->count(); ++i)
            ids << strip->itemAt(i);
        return ids;
    }

    // The side opposite the close button, which macOS puts on the left.
    static QTabBar::ButtonPosition keepSide(const QTabBar *bar)
    {
        const auto closeSide = static_cast<QTabBar::ButtonPosition>(
            bar->style()->styleHint(QStyle::SH_TabBar_CloseButtonPosition, nullptr, bar));
        return closeSide == QTabBar::LeftSide ? QTabBar::RightSide : QTabBar::LeftSide;
    }

    // Where dropped tabs go: before the tab under pos when pos is on its
    // left half, else after it; the end on the empty part of the strip.
    static int dropIndex(const QTabBar *bar, const QPoint &pos)
    {
        const int index = bar->tabAt(pos);
        if (index < 0)
            return bar->count();
        const QRect rect = bar->tabRect(index);
        return pos.x() < rect.center().x() ? index : index + 1;
    }
};

TabStrip::TabStrip(QWidget *parent)
    : QTabBar(parent), d(std::make_unique<Private>())
{
    // Another tab that becomes current, by a click, a key or the tab group
    // view, is selected alone, unless a Ctrl or Shift click selected it first.
    connect(this, &QTabBar::currentChanged, this, [this](int index) {
        const QString id = itemAt(index);
        if (d->selected.contains(id) || id.isEmpty())
            return;
        const bool had = !d->selected.isEmpty();
        d->selected = {id};
        d->anchor = id;
        if (had)
            update();
        emit selectionChanged();
    });
    // The close buttons of a closable strip.
    connect(this, &QTabBar::tabCloseRequested, this, &TabStrip::closeRequested);
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setMovable(true);
    setAcceptDrops(true);
    // Click focus too, so Ctrl+V reaches the strip after a click on a tab.
    // A page or an address field keeps its own Ctrl+V while it has focus.
    setFocusPolicy(Qt::StrongFocus);
}

TabStrip::~TabStrip() = default;

int TabStrip::indexOfItem(const QString &id) const
{
    if (id.isEmpty())
        return -1;
    for (int i = 0; i < count(); ++i) {
        if (itemAt(i) == id)
            return i;
    }
    return -1;
}

QString TabStrip::itemAt(int index) const { return tabData(index).toString(); }

QStringList TabStrip::selectedIds() const
{
    QStringList ids;
    for (int i = 0; i < count(); ++i) {
        if (isSelected(i))
            ids << itemAt(i);
    }
    return ids;
}

bool TabStrip::isSelected(int index) const
{
    if (index < 0 || index >= count())
        return false;
    return index == currentIndex() || d->selected.contains(itemAt(index));
}

void TabStrip::setSelectedIds(const QStringList &ids)
{
    QSet<QString> selected;
    for (const QString &id : ids) {
        if (indexOfItem(id) >= 0)
            selected.insert(id);
    }
    selected.insert(itemAt(currentIndex()));
    selected.remove(QString());
    if (selected == d->selected)
        return;
    d->selected = selected;
    update();
    emit selectionChanged();
}

bool TabStrip::isTemporary(int index) const { return isTemporaryId(itemAt(index)); }

QString TabStrip::temporaryId()
{
    static QAtomicInt next;
    return temporaryPrefix + QString::number(next.fetchAndAddRelaxed(1) + 1);
}

bool TabStrip::isTemporaryId(const QString &id) { return id.startsWith(temporaryPrefix); }

QList<QUrl> TabStrip::addressesOf(const QMimeData *data)
{
    QList<QUrl> urls;
    if (!data)
        return urls;
    if (data->hasUrls()) {
        for (const QUrl &url : data->urls()) {
            if (url.isValid() && !url.isLocalFile())
                urls << url;
        }
        if (!urls.isEmpty())
            return urls;
    }
    if (data->hasText()) {
        const QStringList lines = data->text().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QUrl url = addressOf(line);
            if (!url.isEmpty())
                urls << url;
        }
    }
    return urls;
}

// QTabBar makes the close buttons, on the side the style says, and reports
// their clicks with tabCloseRequested().
void TabStrip::setClosable(bool closable) { setTabsClosable(closable); }

bool TabStrip::isClosable() const { return tabsClosable(); }

// The button finds its tab when clicked, since tabs move.
void TabStrip::setKeepButton(int index, bool shown)
{
    if (index < 0 || index >= count())
        return;
    const ButtonPosition side = Private::keepSide(this);
    QWidget *old = tabButton(index, side);
    // The button comes or goes as a tab becomes temporary or an item's.
    if ((shown && old && old->objectName() == QLatin1String("keepButton")) || (!shown && !old)) {
        updateSeparator();
        return;
    }
    if (!shown) {
        setTabButton(index, side, nullptr);
        old->deleteLater();
        updateSeparator();
        return;
    }
    auto *button = new QToolButton(this);
    button->setObjectName(QStringLiteral("keepButton"));
    button->setIcon(lineIcon(QStringLiteral("keep")));
    button->setIconSize(QSize(12, 12));
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::ArrowCursor);
    button->setFixedSize(16, 16);
    button->setToolTip(tr("Keep"));
    connect(button, &QToolButton::clicked, this, [this, button] {
        const ButtonPosition at = Private::keepSide(this);
        for (int i = 0; i < count(); ++i) {
            if (tabButton(i, at) == button) {
                emit keepRequested(i);
                return;
            }
        }
    });
    setTabButton(index, side, button);
    if (old)
        old->deleteLater();
    updateSeparator();
}

// Drawn as rounded fills by AppStyle, with the current tab in the highlight colour.
// Temporary tabs are in italics, on an amber tint. Only QTabBar's own painting leaves out a tab
// being dragged, which its moving copy draws instead.
bool TabStrip::startsTemporaryTabs(int index) const
{
    return index > 0 && index < count() && isTemporary(index) && !isTemporary(index - 1);
}

QSize TabStrip::tabSizeHint(int index) const
{
    QSize size = QTabBar::tabSizeHint(index);
    if (startsTemporaryTabs(index))
        size.rwidth() += separatorGap;
    return size;
}

// The tab after the separator is drawn, and its buttons and title placed,
// right of the gap, which stays part of the tab for clicks.
void TabStrip::initStyleOption(QStyleOptionTab *option, int tabIndex) const
{
    QTabBar::initStyleOption(option, tabIndex);
    if (startsTemporaryTabs(tabIndex))
        option->rect.setLeft(option->rect.left() + separatorGap);
}

void TabStrip::updateSeparator()
{
    int at = -1;
    for (int i = 0; i < count() && at < 0; ++i) {
        if (startsTemporaryTabs(i))
            at = i;
    }
    if (at == d->separatorAt)
        return;
    d->separatorAt = at;
    // Setting the elide mode lays the tabs out again, with their size hints.
    setElideMode(elideMode());
}

void TabStrip::tabInserted(int index)
{
    QTabBar::tabInserted(index);
    updateSeparator();
}

void TabStrip::tabRemoved(int index)
{
    QTabBar::tabRemoved(index);
    updateSeparator();
}

void TabStrip::paintEvent(QPaintEvent *event)
{
    // Under the labels: the selected tabs other than the current one, in a
    // tint of the highlight, and the other temporary tabs in a tint of amber,
    // so they stand out from the items' tabs.
    // While the selection is hidden, the current tab has no fill of its own.
    const bool currentShown = tabbar::selectionShown(this);
    const bool selectionShown = selectedIds().size() > 1 && currentShown;
    const QColor selectionFill = tints::mix(palette().color(QPalette::Window),
                                            palette().color(QPalette::Active, QPalette::Highlight), selectionStrength);
    const QColor temporaryFill = tints::temporaryTabFill(palette());
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < count(); ++i) {
            if ((currentShown && i == currentIndex()) || !isTabVisible(i))
                continue;
            if (selectionShown && isSelected(i))
                painter.setBrush(selectionFill);
            else if (isTemporary(i))
                painter.setBrush(temporaryFill);
            else
                continue;
            const int gap = startsTemporaryTabs(i) ? separatorGap : 0;
            painter.drawRoundedRect(QRectF(tabRect(i)).adjusted(1.5 + gap, 2.5, -1.5, -2.5), tabRadius, tabRadius);
        }
    }
    for (int i = 0; i < count(); ++i) {
        if (!startsTemporaryTabs(i) || !isTabVisible(i))
            continue;
        const QRect tab = tabRect(i);
        QColor line = palette().color(QPalette::WindowText);
        line.setAlpha(separatorAlpha);
        QPainter painter(this);
        painter.setPen(line);
        const int x = tab.left() + separatorGap / 2;
        painter.drawLine(x, tab.top() + separatorInset, x, tab.bottom() - separatorInset);
    }
    if (d->dragging) {
        QTabBar::paintEvent(event);
        return;
    }
    tabbar::paintTabs(this, [this](int index) { return isTemporary(index); });
}

// Ctrl+click adds a tab to the selection, or takes it out; Shift+click
// selects the tabs from the anchor to it. Either way the tab clicked into the
// selection becomes current. A plain press on a selected tab keeps the
// selection until the button is let go, so the tabs can be dragged.
void TabStrip::mousePressEvent(QMouseEvent *event)
{
    d->clearPress();
    const int index = tabAt(event->position().toPoint());
    const QString id = itemAt(index);
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    if (event->button() == Qt::LeftButton && index >= 0) {
        const bool toggle = modifiers & Qt::ControlModifier;
        const bool range = modifiers & Qt::ShiftModifier;
        if (toggle && !range && isSelected(index) && selectedIds().size() > 1) {
            // Out of the selection. The current tab passes to the nearest
            // selected tab, which keeps the selection.
            d->selected.remove(id);
            if (index == currentIndex()) {
                int next = -1;
                for (int distance = 1; next < 0 && distance < count(); ++distance) {
                    if (isSelected(index + distance))
                        next = index + distance;
                    else if (isSelected(index - distance))
                        next = index - distance;
                }
                d->selected.insert(itemAt(next));
                setCurrentIndex(next);
            }
            update();
            emit selectionChanged();
            event->accept();
            return;
        }
        if (toggle || range) {
            // Ctrl+Shift adds the range to the selection; Shift alone
            // replaces it.
            QSet<QString> selected;
            if (toggle) {
                selected = d->selected;
                selected.insert(itemAt(currentIndex()));
            }
            if (range) {
                int from = indexOfItem(d->anchor);
                if (from < 0)
                    from = currentIndex();
                for (int i = qMin(from, index); i <= qMax(from, index); ++i)
                    selected.insert(itemAt(i));
            } else {
                selected.insert(id);
                d->anchor = id;
            }
            selected.remove(QString());
            d->selected = selected;
            update();
            emit selectionChanged();
        } else if (isSelected(index) && selectedIds().size() > 1) {
            d->selectOnRelease = true;
        }
        d->pressId = id;
        d->pressOrder = Private::order(this);
        d->pressPos = event->position().toPoint();
    }
    // The tab becomes current; it is in the selection made above, so the
    // selection stays.
    QTabBar::mousePressEvent(event);
}

// A drag along the strip reorders, as QTabBar does. An item's tab dragged
// well above or below the strip leaves it as a sidebar item row, to drop on
// a tab group in the sidebar. The tabs it passed on the way go
// back to where they were. A temporary tab stays.
void TabStrip::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint pos = event->position().toPoint();
    if (!d->pressId.isEmpty() && (event->buttons() & Qt::LeftButton)) {
        if ((pos - d->pressPos).manhattanLength() >= QApplication::startDragDistance())
            d->dragging = true;
        const bool out = pos.y() < -leaveDistance || pos.y() > height() + leaveDistance;
        if (out && !isTemporaryId(d->pressId)) {
            const QString id = d->pressId;
            const QStringList order = d->pressOrder;
            // The pressed tab with the other selected items, in tab order.
            QStringList ids;
            if (isSelected(indexOfItem(id))) {
                for (const QString &each : order) {
                    if (!isTemporaryId(each) && isSelected(indexOfItem(each)))
                        ids << each;
                }
            }
            if (ids.isEmpty())
                ids << id;
            d->clearPress();
            // Ends QTabBar's own move first, so the tab settles in the strip.
            QMouseEvent release(QEvent::MouseButtonRelease, event->position(), event->globalPosition(),
                                Qt::LeftButton, Qt::NoButton, event->modifiers());
            QTabBar::mouseReleaseEvent(&release);
            for (int i = 0; i < order.size(); ++i) {
                const int at = indexOfItem(order.at(i));
                if (at >= 0 && at != i)
                    moveTab(at, i);
            }
            update();
            QPointer<TabStrip> self(this);
            startItemDrag(ids);
            if (self)
                update();
            return;
        }
        if (out)
            return;
    }
    QTabBar::mouseMoveEvent(event);
}

void TabStrip::startItemDrag(const QStringList &ids)
{
    if (ids.isEmpty())
        return;
    auto *drag = new QDrag(this);
    drag->setMimeData(dragdata::makeRow({SidebarModel::Kind::Item, ids.first(), ids.mid(1)}));
    drag->exec(Qt::MoveAction);
}

// A middle click on a tab asks to close it, as in web browsers; only a
// temporary tab closes. A tab let go
// after a drag that changed the order reports it once, after QTabBar has
// settled the tab.
void TabStrip::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        const int index = tabAt(event->position().toPoint());
        if (index >= 0) {
            emit closeRequested(index);
            return;
        }
    }
    QString dragged;
    QString edit;
    if (event->button() == Qt::LeftButton) {
        if (!d->pressId.isEmpty() && Private::order(this) != d->pressOrder)
            dragged = d->pressId;
        if (!d->dragging)
            edit = d->editOnRelease;
        // A click on a tab of the selection, without a drag, selects it alone.
        if (d->selectOnRelease && !d->dragging && indexOfItem(d->pressId) >= 0)
            setSelectedIds({d->pressId});
        d->clearPress();
    }
    QTabBar::mouseReleaseEvent(event);
    update();
    if (!dragged.isEmpty())
        updateSeparator();
    if (!dragged.isEmpty() && indexOfItem(dragged) >= 0)
        emit tabDragged(dragged);
    else if (!edit.isEmpty() && indexOfItem(edit) >= 0)
        emit editRequested(indexOfItem(edit));
}

// QTabBar handles the second press of a double-click as a press. A plain
// double-click on a tab then asks for its edit when the button is let go;
// Ctrl and Shift keep their meaning for the selection.
void TabStrip::mouseDoubleClickEvent(QMouseEvent *event)
{
    QTabBar::mouseDoubleClickEvent(event);
    const int index = tabAt(event->position().toPoint());
    const bool plain = !(event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier));
    if (event->button() == Qt::LeftButton && index >= 0 && plain && !d->pressId.isEmpty())
        d->editOnRelease = itemAt(index);
}

void TabStrip::contextMenuEvent(QContextMenuEvent *event)
{
    emit menuRequested(tabAt(event->pos()), event->globalPos());
    event->accept();
}

void TabStrip::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Paste)) {
        const QList<QUrl> urls = addressesOf(QGuiApplication::clipboard()->mimeData());
        if (!urls.isEmpty())
            emit urlsDropped(currentIndex() + 1, urls);
        event->accept();
        return;
    }
    QTabBar::keyPressEvent(event);
}

// A vertical wheel, or a sideways one, scrolls the tabs by a tab a notch
// (120 eighths of a degree), as the scroll buttons do: down or right shows
// the tabs after. QTabBar's own wheel changes the current tab, which makes
// a page load. A sideways swipe on a touchpad keeps QTabBar's smooth scroll
// where QTabBar has one: it ignores the wheel if the style says so, as the
// macOS style does, and takes a device without pixel scrolling for a wheel.
// Elsewhere a swipe scrolls by a tab a notch too. With every tab in view, the
// wheel does nothing.
void TabStrip::wheelEvent(QWheelEvent *event)
{
    const QPoint angle = event->angleDelta();
    if (!event->pixelDelta().isNull() && std::abs(angle.x()) > std::abs(angle.y())
        && event->device()->capabilities().testFlag(QInputDevice::Capability::PixelScroll)
        && style()->styleHint(QStyle::SH_TabBar_AllowWheelScrolling, nullptr, this)) {
        QTabBar::wheelEvent(event);
        return;
    }
    event->accept();
    // A new swipe does not add to what the last one left.
    if (event->phase() == Qt::ScrollBegin)
        d->wheelRest = 0;
    const int delta = std::abs(angle.y()) >= std::abs(angle.x()) ? angle.y() : angle.x();
    if (delta == 0)
        return;
    // A turn the other way starts again.
    if ((delta < 0) != (d->wheelRest < 0))
        d->wheelRest = 0;
    d->wheelRest += delta;
    constexpr int notch = 120;
    const Qt::ArrowType towards = d->wheelRest < 0 ? Qt::RightArrow : Qt::LeftArrow;
    QToolButton *button = nullptr;
    for (QToolButton *child : findChildren<QToolButton *>(Qt::FindDirectChildrenOnly)) {
        if (child->arrowType() == towards)
            button = child;
    }
    while (std::abs(d->wheelRest) >= notch) {
        d->wheelRest += d->wheelRest < 0 ? notch : -notch;
        if (!button || !button->isVisible() || !button->isEnabled()) {
            d->wheelRest = 0;
            return;
        }
        button->click();
    }
}

void TabStrip::dragEnterEvent(QDragEnterEvent *event)
{
    if (!addressesOf(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    QTabBar::dragEnterEvent(event);
}

void TabStrip::dragMoveEvent(QDragMoveEvent *event)
{
    if (!addressesOf(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    QTabBar::dragMoveEvent(event);
}

void TabStrip::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = addressesOf(event->mimeData());
    if (urls.isEmpty()) {
        QTabBar::dropEvent(event);
        return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    emit urlsDropped(Private::dropIndex(this, event->position().toPoint()), urls);
}

} // namespace mirantepages
