#include "ui/TabStrip.h"

#include "ui/DragData.h"
#include "ui/LineIcons.h"
#include "ui/TabBars.h"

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
#include <QKeySequence>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPointer>
#include <QStyle>
#include <QToolButton>
#include <QVariant>

namespace mirantepages {

namespace {

const QString temporaryPrefix = QStringLiteral("temporary:");

// How far above or below the strip a tab is dragged before it leaves it.
constexpr int leaveDistance = 30;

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
    // The left button's press on a tab, for a drag out of the strip.
    int pressIndex = -1;
    QPoint pressPos;
    bool dragging = false;   // the press moved: QTabBar is moving the tab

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
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setMovable(true);
    setTabsClosable(true);
    setAcceptDrops(true);
    // Click focus too, so Ctrl+V reaches the strip after a click on a tab.
    // A page or an address field keeps its own Ctrl+V while it has focus.
    setFocusPolicy(Qt::StrongFocus);
    connect(this, &QTabBar::tabCloseRequested, this, &TabStrip::closeRequested);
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

// The button finds its tab when clicked, since tabs move.
void TabStrip::setKeepButton(int index, bool shown)
{
    if (index < 0 || index >= count())
        return;
    const ButtonPosition side = Private::keepSide(this);
    QWidget *old = tabButton(index, side);
    if (shown && old && old->objectName() == QLatin1String("keepButton"))
        return;
    if (!shown && !old)
        return;
    if (!shown) {
        setTabButton(index, side, nullptr);
        old->deleteLater();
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
}

// Drawn as the top tab bar's tabs are, so each bar shows its own current tab.
// Temporary tabs are in italics. Only QTabBar's own painting leaves out a tab
// being dragged, which its moving copy draws instead.
void TabStrip::paintEvent(QPaintEvent *event)
{
    if (d->dragging) {
        QTabBar::paintEvent(event);
        return;
    }
    tabbar::paintTabs(this, [this](int index) { return isTemporary(index); });
}

void TabStrip::mousePressEvent(QMouseEvent *event)
{
    d->dragging = false;
    d->pressIndex = -1;
    if (event->button() == Qt::LeftButton) {
        d->pressIndex = tabAt(event->position().toPoint());
        d->pressPos = event->position().toPoint();
    }
    QTabBar::mousePressEvent(event);
}

// A drag along the strip reorders, as QTabBar does. An item's tab dragged
// well above or below the strip leaves it as a sidebar item row, to drop on
// a top tab or a tab group in the sidebar. A temporary tab stays.
void TabStrip::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint pos = event->position().toPoint();
    if (d->pressIndex >= 0 && (event->buttons() & Qt::LeftButton)) {
        if ((pos - d->pressPos).manhattanLength() >= QApplication::startDragDistance())
            d->dragging = true;
        const bool out = pos.y() < -leaveDistance || pos.y() > height() + leaveDistance;
        if (out && !isTemporary(d->pressIndex)) {
            const QString id = itemAt(d->pressIndex);
            // Ends QTabBar's own move first, so the tab settles in the strip.
            QMouseEvent release(QEvent::MouseButtonRelease, event->position(), event->globalPosition(),
                                Qt::LeftButton, Qt::NoButton, event->modifiers());
            QTabBar::mouseReleaseEvent(&release);
            d->pressIndex = -1;
            d->dragging = false;
            update();
            QPointer<TabStrip> self(this);
            auto *drag = new QDrag(this);
            drag->setMimeData(dragdata::makeRow({SidebarModel::Kind::Item, id}));
            drag->exec(Qt::MoveAction);
            if (self)
                update();
            return;
        }
        if (out)
            return;
    }
    QTabBar::mouseMoveEvent(event);
}

// A middle click on a tab asks to close it, as in web browsers.
void TabStrip::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        const int index = tabAt(event->position().toPoint());
        if (index >= 0) {
            emit closeRequested(index);
            return;
        }
    }
    if (event->button() == Qt::LeftButton) {
        d->pressIndex = -1;
        d->dragging = false;
    }
    QTabBar::mouseReleaseEvent(event);
    update();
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
