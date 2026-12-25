#include "ui/MainToolBar.h"

#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/ColourDot.h"
#include "platform/Shortcuts.h"
#include "ui/FrameColour.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QToolButton>

#include <algorithm>
#include <utility>

namespace mirantepages {

namespace {

// "Text (shortcut)", with the shortcut as the system writes it, such as ⌘K
// on macOS and Ctrl+K elsewhere. Text alone when the system binds no
// shortcut, as for Preferences on Windows.
QString withShortcut(const QString &text, const QKeySequence &keys)
{
    if (keys.isEmpty())
        return text;
    return MainToolBar::tr("%1 (%2)").arg(text, keys.toString(QKeySequence::NativeText));
}

// A widget that takes the free width, so the search field sits in the
// middle.
QWidget *spacer(QWidget *parent)
{
    auto *widget = new QWidget(parent);
    widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return widget;
}

// The Downloads button: its icon, with a ring around it while downloads
// run, as Chrome's download button shows them.
class DownloadsButton : public QToolButton {
public:
    using QToolButton::QToolButton;

    void setProgress(int count, double share)
    {
        active = count;
        progress = share;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QToolButton::paintEvent(event);
        if (active <= 0)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const int side = std::min(width(), height()) - 4;
        const QRectF ring(QPointF((width() - side) / 2.0, (height() - side) / 2.0), QSizeF(side, side));
        QColor track = palette().color(QPalette::Highlight);
        track.setAlphaF(0.25);
        painter.setPen(QPen(track, 2));
        painter.drawEllipse(ring);
        // Unknown sizes show a quarter of the ring.
        const double share = progress < 0 ? 0.25 : progress;
        painter.setPen(QPen(palette().color(QPalette::Highlight), 2, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(ring, 90 * 16, -int(share * 360 * 16));
    }

private:
    int active = 0;
    double progress = -1;
};

} // namespace

struct MainToolBar::Private {
    const Model &model;
    const GroupFilter &filter;
    QComboBox *groups = nullptr;
    QToolButton *sidebar = nullptr;
    QToolButton *back = nullptr;
    QToolButton *forward = nullptr;
    QToolButton *add = nullptr;
    QToolButton *inbox = nullptr;
    QToolButton *settings = nullptr;
    DownloadsButton *downloads = nullptr;
    QLineEdit *search = nullptr;
    QAction *searchIcon = nullptr;
    std::function<void(QMenu *)> newMenuFiller;
    QColor frameColour;   // invalid for the system's

    // AppStyle draws the group box and the search field on the frame. The
    // list of the group box has the frame's colour too, and the field a
    // shade of it.
    void applyFrameColour(MainToolBar *bar)
    {
        const QPalette app = QApplication::palette();
        const QIcon icon = lineIcon(QStringLiteral("search"));
        const bool framed = frameColour.isValid();
        QPalette field;
        QPalette box;
        if (framed) {
            box = framecolour::palette(app, frameColour);
            box.setColor(QPalette::Base, frameColour);
            box.setColor(QPalette::Button, frameColour);
            const QColor shade = framecolour::fieldColour(frameColour);
            field = framecolour::palette(app, shade);
            field.setColor(QPalette::Base, shade);
        }
        framecolour::setFramed(bar, framed);
        bar->setAutoFillBackground(framed);
        bar->setPalette(framed ? framecolour::palette(app, frameColour) : QPalette());
        groups->setPalette(box);
        search->setPalette(field);
        searchIcon->setIcon(framed ? framecolour::readableIcon(icon, QSize(16, 16), search->devicePixelRatioF(), field)
                                   : icon);
    }

    Private(const Model &model, const GroupFilter &filter) : model(model), filter(filter) {}

    // The Inbox button shows its number of entries after its name while it
    // holds any, as the sidebar's Inbox row does. Only the entries the group
    // filter shows count.
    void updateInbox()
    {
        const auto count = qsizetype(filter.inboxEntries().size());
        inbox->setText(count > 0 ? MainToolBar::tr("Inbox %1").arg(count) : MainToolBar::tr("Inbox"));
        inbox->setToolTip(count > 0 ? MainToolBar::tr("Inbox (%1)").arg(count) : MainToolBar::tr("Inbox"));
    }

    // All Groups, then the groups in the sidebar's order with a dot in
    // their colour, the filter's choice selected.
    void updateGroups()
    {
        const QSignalBlocker blocker(groups);
        groups->clear();
        groups->addItem(lineIcon(QStringLiteral("filter")), MainToolBar::tr("All Groups"), QString());
        for (const Group *group : sorting::sortedGroups(model.groups()))
            groups->addItem(colourDot(QColor(groupcolours::of(*group))), group->name, group->id);
        groups->setCurrentIndex(std::max(0, groups->findData(filter.groupId())));
    }
};

MainToolBar::MainToolBar(const Model &model, const GroupFilter &filter, QWidget *parent)
    : QToolBar(tr("Toolbar"), parent), d(std::make_unique<Private>(model, filter))
{
    setObjectName(QStringLiteral("mainToolBar"));
    setMovable(false);
    setFloatable(false);
    setIconSize(QSize(16, 16));
    // No menu to hide the toolbar: View > Sidebar is the only thing it holds
    // that has to stay reachable, and it has its own menu item.
    setContextMenuPolicy(Qt::PreventContextMenu);

    d->sidebar = new QToolButton(this);
    d->sidebar->setObjectName(QStringLiteral("toolbarSidebar"));
    d->sidebar->setIcon(lineIcon(QStringLiteral("sidebar")));
    d->sidebar->setToolTip(withShortcut(tr("Sidebar"), QKeySequence(Qt::Key_F4)));
    d->sidebar->setCheckable(true);
    d->sidebar->setChecked(true);
    connect(d->sidebar, &QToolButton::toggled, this, &MainToolBar::sidebarToggled);
    addWidget(d->sidebar);

    // Back and Forward, through what the page area showed; the window
    // enables them.
    d->back = new QToolButton(this);
    d->back->setObjectName(QStringLiteral("toolbarBack"));
    d->back->setIcon(lineIcon(QStringLiteral("back")));
    d->back->setToolTip(withShortcut(tr("Back"), platform::historyBackKey()));
    d->back->setEnabled(false);
    connect(d->back, &QToolButton::clicked, this, &MainToolBar::backRequested);
    addWidget(d->back);
    d->forward = new QToolButton(this);
    d->forward->setObjectName(QStringLiteral("toolbarForward"));
    d->forward->setIcon(lineIcon(QStringLiteral("forward")));
    d->forward->setToolTip(withShortcut(tr("Forward"), platform::historyForwardKeys().constFirst()));
    d->forward->setEnabled(false);
    connect(d->forward, &QToolButton::clicked, this, &MainToolBar::forwardRequested);
    addWidget(d->forward);

    // Built each time it opens, from what is shown then.
    auto *newMenu = new QMenu(this);
    newMenu->setObjectName(QStringLiteral("toolbarNewMenu"));
    connect(newMenu, &QMenu::aboutToShow, this, [this, newMenu] {
        newMenu->clear();
        if (d->newMenuFiller)
            d->newMenuFiller(newMenu);
    });
    d->add = new QToolButton(this);
    d->add->setObjectName(QStringLiteral("toolbarNew"));
    d->add->setIcon(lineIcon(QStringLiteral("add")));
    d->add->setText(tr("New"));
    d->add->setToolTip(tr("New…"));
    d->add->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    d->add->setMenu(newMenu);
    d->add->setPopupMode(QToolButton::InstantPopup);
    addWidget(d->add);

    d->inbox = new QToolButton(this);
    d->inbox->setObjectName(QStringLiteral("toolbarInbox"));
    d->inbox->setIcon(lineIcon(QStringLiteral("inbox")));
    d->inbox->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    d->inbox->setToolTip(withShortcut(tr("Inbox"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_1)));
    connect(d->inbox, &QToolButton::clicked, this, &MainToolBar::inboxRequested);
    addWidget(d->inbox);

    // The group filter. A choice goes to the window, which sets the filter;
    // the box follows the filter.
    d->groups = new QComboBox(this);
    d->groups->setObjectName(QStringLiteral("toolbarGroups"));
    d->groups->setToolTip(withShortcut(tr("Show only one group"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G)));
    d->groups->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    d->groups->setFocusPolicy(Qt::TabFocus);
    connect(d->groups, &QComboBox::activated, this,
            [this](int index) { emit groupFilterChosen(d->groups->itemData(index).toString()); });
    addWidget(d->groups);

    addWidget(spacer(this));

    // Looks like a search field, but only opens the switcher, which has the
    // real one. It takes no focus, so Tab never stops on it.
    d->search = new QLineEdit(this);
    d->search->setObjectName(QStringLiteral("toolbarSearch"));
    d->search->setReadOnly(true);
    d->search->setFocusPolicy(Qt::NoFocus);
    d->search->setCursor(Qt::PointingHandCursor);
    // No Copy and Select All menu for a field that holds nothing.
    d->search->setContextMenuPolicy(Qt::PreventContextMenu);
    d->search->setPlaceholderText(withShortcut(tr("Search tasks, tab groups and pages"), QKeySequence(Qt::CTRL | Qt::Key_K)));
    d->search->setToolTip(withShortcut(tr("Go To…"), QKeySequence(Qt::CTRL | Qt::Key_K)));
    // The icon is a button of its own, which the event filter does not see.
    d->searchIcon = d->search->addAction(lineIcon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    connect(d->searchIcon, &QAction::triggered, this, &MainToolBar::goToRequested);
    d->search->setMinimumWidth(200);
    d->search->setMaximumWidth(520);
    d->search->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    d->search->installEventFilter(this);
    addWidget(d->search);

    addWidget(spacer(this));

    d->downloads = new DownloadsButton(this);
    d->downloads->setObjectName(QStringLiteral("toolbarDownloads"));
    d->downloads->setIcon(lineIcon(QStringLiteral("download")));
    d->downloads->setToolTip(withShortcut(tr("Downloads"), platform::downloadsKey()));
    connect(d->downloads, &QToolButton::clicked, this, &MainToolBar::downloadsRequested);
    // A widget of a toolbar hides through its action.
    addWidget(d->downloads)->setVisible(false);

    d->settings = new QToolButton(this);
    d->settings->setObjectName(QStringLiteral("toolbarSettings"));
    d->settings->setIcon(lineIcon(QStringLiteral("settings")));
    d->settings->setToolTip(withShortcut(tr("Settings"), QKeySequence(QKeySequence::Preferences)));
    connect(d->settings, &QToolButton::clicked, this, &MainToolBar::settingsRequested);
    addWidget(d->settings);

    connect(&model, &Model::inboxEntryAdded, this, [this] { d->updateInbox(); });
    connect(&model, &Model::inboxEntryChanged, this, [this] { d->updateInbox(); });
    connect(&model, &Model::inboxEntryRemoved, this, [this] { d->updateInbox(); });
    connect(&model, &Model::modelReset, this, [this] {
        d->updateInbox();
        d->updateGroups();
    });
    for (auto signal : {&Model::groupAdded, &Model::groupChanged, &Model::groupRemoved})
        connect(&model, signal, this, [this] { d->updateGroups(); });
    connect(&filter, &GroupFilter::changed, this, [this] {
        d->updateInbox();
        d->updateGroups();
    });
    d->updateInbox();
    d->updateGroups();
}

MainToolBar::~MainToolBar()
{
    // The search field outlives d, so its events must not reach it.
    d->search->removeEventFilter(this);
}

void MainToolBar::setNewMenuFiller(std::function<void(QMenu *menu)> filler) { d->newMenuFiller = std::move(filler); }

void MainToolBar::setSidebarShown(bool shown)
{
    const QSignalBlocker blocker(d->sidebar);
    d->sidebar->setChecked(shown);
}

void MainToolBar::setFrameColour(const QColor &colour)
{
    if (colour == d->frameColour)
        return;
    d->frameColour = colour;
    d->applyFrameColour(this);
}

void MainToolBar::changeEvent(QEvent *event)
{
    QToolBar::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange && d && d->frameColour.isValid())
        d->applyFrameColour(this);
}

void MainToolBar::setHistory(bool canGoBack, bool canGoForward)
{
    d->back->setEnabled(canGoBack);
    d->forward->setEnabled(canGoForward);
}

QToolButton *MainToolBar::sidebarButton() const { return d->sidebar; }
QToolButton *MainToolBar::backButton() const { return d->back; }
QToolButton *MainToolBar::forwardButton() const { return d->forward; }
QToolButton *MainToolBar::newButton() const { return d->add; }
QToolButton *MainToolBar::inboxButton() const { return d->inbox; }
QToolButton *MainToolBar::settingsButton() const { return d->settings; }
QToolButton *MainToolBar::downloadsButton() const { return d->downloads; }

void MainToolBar::setDownloads(bool shown, int active, double progress)
{
    for (QAction *action : actions()) {
        if (widgetForAction(action) == d->downloads)
            action->setVisible(shown);
    }
    d->downloads->setProgress(active, progress);
    const QString text = active > 0 ? tr("Downloads: %1 in progress").arg(active) : tr("Downloads");
    d->downloads->setToolTip(withShortcut(text, platform::downloadsKey()));
}
QLineEdit *MainToolBar::searchField() const { return d->search; }
QComboBox *MainToolBar::groupBox() const { return d->groups; }

// A left click on the search field opens the switcher.
bool MainToolBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == d->search && event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        emit goToRequested();
        return true;
    }
    return QToolBar::eventFilter(watched, event);
}

} // namespace mirantepages
