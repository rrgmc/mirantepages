// Adapted from mirante-core src/ui/Sidebar.cpp.
#include "ui/Sidebar.h"

#include "core/Model.h"
#include "ui/DisplayNames.h"
#include "ui/LineIcons.h"
#include "ui/SidebarDelegate.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QSet>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <utility>

namespace mirantepages {

namespace {

// How much of the window text colour darkens the sidebar's background.
constexpr qreal backgroundStrength = 0.04;

// A label that elides its text at the right when it is narrower than the
// text, so a long workspace name does not widen the sidebar. text() stays
// the whole text.
class ElidedLabel : public QLabel {
public:
    using QLabel::QLabel;

    QSize minimumSizeHint() const override { return {0, QLabel::minimumSizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        const QRect rect = contentsRect();
        const QString elided = fontMetrics().elidedText(text(), Qt::ElideRight, rect.width());
        style()->drawItemText(&painter, rect, int(alignment()), palette(), isEnabled(), elided, foregroundRole());
    }
};

// A light grey behind the whole sidebar, a little darker than the window, as
// in macOS sidebars. It is mixed from the application's palette, so calling
// this again when that palette changes replaces it instead of adding to it.
// The palette is set only when the colour changes, since setting it sends
// another PaletteChange.
void applyBackground(QWidget *sidebar)
{
    const QPalette base = QApplication::palette();
    QPalette palette = sidebar->palette();
    bool changed = false;
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        const QColor grey = tints::mix(base.color(group, QPalette::Window), base.color(group, QPalette::WindowText),
                                       backgroundStrength);
        if (palette.color(group, QPalette::Window) != grey) {
            palette.setColor(group, QPalette::Window, grey);
            changed = true;
        }
    }
    if (changed)
        sidebar->setPalette(palette);
}

QToolButton *headerButton(QWidget *parent, const QString &objectName, const QString &icon, const QString &text)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setIcon(lineIcon(icon));
    button->setText(text);
    button->setToolTip(text);
    button->setAutoRaise(true);
    return button;
}

// The keys on the tree that act on the current row: Delete, and Backspace on
// macOS, remove it; F2 edits it. When the row takes the key, the filter
// accepts its ShortcutOverride, so a menu shortcut on the same key does not
// take it while the tree has the focus.
class KeyFilter : public QObject {
public:
    // Whether the current row takes the key; it acts on it only if act is true.
    using Handler = std::function<bool(int key, bool act)>;

    KeyFilter(QObject *parent, Handler handler) : QObject(parent), handler(std::move(handler)) {}

    static bool isRowKey(const QKeyEvent *event)
    {
        if (event->modifiers() & ~(Qt::KeypadModifier | Qt::ShiftModifier))
            return false;
        switch (event->key()) {
        case Qt::Key_Delete:
        case Qt::Key_F2:
            return true;
#ifdef Q_OS_MACOS
        case Qt::Key_Backspace:
            return true;
#endif
        default:
            return false;
        }
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (isRowKey(key)) {
                const bool act = event->type() == QEvent::KeyPress;
                if (handler(key->key(), act)) {
                    event->accept();
                    return true;
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    Handler handler;
};

} // namespace

struct Sidebar::Private {
    const Model &model;
    SidebarModel *sidebarModel = nullptr;
    SidebarTree *tree = nullptr;
    ElidedLabel *name = nullptr;
    QToolButton *filter = nullptr;
    QToolButton *add = nullptr;
    QObject *keyFilter = nullptr;
    MenuFiller menuFiller;
    MenuFiller addMenuFiller;

    // Expansion survives a reset of the model, by id. Groups and projects
    // start expanded, so the user's collapsed ones are kept; tasks and tab
    // groups start collapsed, so the expanded ones are kept.
    QSet<QString> collapsed;
    QSet<QString> expanded;
    QString currentId;

    explicit Private(const Model &m) : model(m) {}

    SidebarModel::Kind kind(const QModelIndex &index) const
    {
        return SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());
    }

    QString id(const QModelIndex &index) const { return index.data(SidebarModel::IdRole).toString(); }

    static bool startsCollapsed(SidebarModel::Kind kind)
    {
        return kind == SidebarModel::Kind::Task || kind == SidebarModel::Kind::TabGroup;
    }

    void applyExpansion(const QModelIndex &parent)
    {
        const int rows = sidebarModel->rowCount(parent);
        for (int row = 0; row < rows; ++row) {
            const QModelIndex index = sidebarModel->index(row, 0, parent);
            if (sidebarModel->rowCount(index) == 0)
                continue;
            const SidebarModel::Kind k = kind(index);
            const QString entityId = id(index);
            const bool expand = startsCollapsed(k) ? expanded.contains(entityId) : !collapsed.contains(entityId);
            if (tree->isExpanded(index) != expand)
                tree->setExpanded(index, expand);
            applyExpansion(index);
        }
    }

    // Calls fn for every entry of the given kind under parent. It does not
    // look inside the entries it finds.
    void forEach(SidebarModel::Kind wanted, const QModelIndex &parent,
                 const std::function<void(const QModelIndex &)> &fn)
    {
        for (int row = 0; row < sidebarModel->rowCount(parent); ++row) {
            const QModelIndex index = sidebarModel->index(row, 0, parent);
            if (kind(index) == wanted)
                fn(index);
            else
                forEach(wanted, index, fn);
        }
    }

    // Whether some entry of the given kind that has contents is open.
    bool anyExpanded(SidebarModel::Kind wanted)
    {
        bool found = false;
        forEach(wanted, {}, [&](const QModelIndex &index) {
            found = found || (sidebarModel->rowCount(index) > 0 && tree->isExpanded(index));
        });
        return found;
    }

    // Whether some entry of the given kind that has contents is closed.
    bool anyCollapsed(SidebarModel::Kind wanted)
    {
        bool found = false;
        forEach(wanted, {}, [&](const QModelIndex &index) {
            found = found || (sidebarModel->rowCount(index) > 0 && !tree->isExpanded(index));
        });
        return found;
    }

    void updateName()
    {
        const QString text = displaynames::workspaceName(model.workspace());
        name->setText(text);
        name->setToolTip(text);
    }
};

Sidebar::Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(model))
{
    // The tree takes the sidebar's grey as its background.
    setAutoFillBackground(true);
    applyBackground(this);

    d->sidebarModel = new SidebarModel(model, kinds, this);

    // Header: the workspace's name, then the buttons.
    d->name = new ElidedLabel(this);
    d->name->setObjectName(QStringLiteral("workspaceName"));
    QFont bold = d->name->font();
    bold.setBold(true);
    d->name->setFont(bold);
    d->name->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    d->name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    d->updateName();
    connect(&model, &Model::workspaceChanged, this, [this] { d->updateName(); });
    connect(&model, &Model::modelReset, this, [this] { d->updateName(); });

    d->filter = headerButton(this, QStringLiteral("showClosedTasks"), QStringLiteral("filter"),
                             tr("Show done and archived tasks"));
    d->filter->setCheckable(true);
    connect(d->filter, &QToolButton::toggled, this, &Sidebar::setShowClosedTasks);

    // Expand or collapse at once. A second press goes one level further:
    // expanding opens the projects first, then the tasks; collapsing closes
    // the tasks first, then the projects. Groups open and close by hand only.
    auto *expand = headerButton(this, QStringLiteral("expandAll"), QStringLiteral("expand-all"), tr("Expand all"));
    connect(expand, &QToolButton::clicked, this, &Sidebar::expandAll);
    auto *collapse =
        headerButton(this, QStringLiteral("collapseAll"), QStringLiteral("collapse-all"), tr("Collapse all"));
    connect(collapse, &QToolButton::clicked, this, &Sidebar::collapseAll);

    // The + button: a menu of what can be made, filled when it opens, for
    // the current row. There is no plus line icon in resources/icons yet, so
    // it shows a plus sign as text.
    d->add = new QToolButton(this);
    d->add->setObjectName(QStringLiteral("add"));
    d->add->setText(tr("+"));
    d->add->setToolTip(tr("New group, project, task or tab group"));
    d->add->setAutoRaise(true);
    d->add->setPopupMode(QToolButton::InstantPopup);
    auto *addMenu = new QMenu(d->add);
    addMenu->setObjectName(QStringLiteral("addMenu"));
    d->add->setMenu(addMenu);
    connect(addMenu, &QMenu::aboutToShow, this, [this, addMenu] {
        addMenu->clear();
        if (d->addMenuFiller)
            d->addMenuFiller(addMenu, currentKind(), currentId());
    });

    auto *header = new QHBoxLayout;
    header->setContentsMargins(12, 4, 4, 4);
    header->addWidget(d->name, 1);
    header->addWidget(d->add);
    header->addWidget(d->filter);
    header->addWidget(expand);
    header->addWidget(collapse);

    // The tree.
    d->tree = new SidebarTree(this);
    d->tree->setModel(d->sidebarModel);
    d->tree->setItemDelegate(new SidebarDelegate(d->tree));
    d->tree->setHeaderHidden(true);
    d->tree->setFrameShape(QFrame::NoFrame);
    d->tree->setSelectionMode(QAbstractItemView::SingleSelection);
    // Rows are dragged among their siblings and onto their parents, and Inbox
    // entries onto tab groups. The model asks for the move; see SidebarModel.
    d->tree->setDragEnabled(true);
    d->tree->setDragDropMode(QAbstractItemView::DragDrop);
    d->tree->setDefaultDropAction(Qt::MoveAction);
    d->tree->setDropIndicatorShown(true);
    d->tree->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(d->tree, 1);

    // Expansion and the current row across resets.
    connect(d->tree, &QTreeView::collapsed, this, [this](const QModelIndex &index) {
        if (Private::startsCollapsed(d->kind(index)))
            d->expanded.remove(d->id(index));
        else
            d->collapsed.insert(d->id(index));
    });
    connect(d->tree, &QTreeView::expanded, this, [this](const QModelIndex &index) {
        if (Private::startsCollapsed(d->kind(index)))
            d->expanded.insert(d->id(index));
        else
            d->collapsed.remove(d->id(index));
    });
    connect(d->sidebarModel, &QAbstractItemModel::modelAboutToBeReset, this,
            [this] { d->currentId = d->id(d->tree->currentIndex()); });
    connect(d->sidebarModel, &QAbstractItemModel::modelReset, this, [this] {
        d->applyExpansion({});
        const QModelIndex current = d->sidebarModel->indexOf(d->currentId);
        if (current.isValid())
            d->tree->setCurrentIndex(current);
    });
    d->applyExpansion({});

    // Opening: a click on the Inbox, the Trash, a tab group or an item, or
    // Enter on it.
    // A click on a branch arrow only expands or collapses, and emits no click.
    const auto open = [this](const QModelIndex &index) {
        switch (d->kind(index)) {
        case SidebarModel::Kind::Inbox:
            emit inboxOpenRequested();
            break;
        case SidebarModel::Kind::Trash:
            emit trashOpenRequested();
            break;
        case SidebarModel::Kind::TabGroup:
            emit tabGroupOpenRequested(d->id(index), {});
            break;
        case SidebarModel::Kind::Item:
            emit tabGroupOpenRequested(index.data(SidebarModel::TabGroupIdRole).toString(), d->id(index));
            break;
        default:
            break;
        }
    };
    connect(d->tree, &QTreeView::clicked, this, open);
    connect(d->tree, &SidebarTree::enterPressed, this, open);

    // The context menu of a row, filled by the menu filler. Nothing shows
    // when it stays empty.
    connect(d->tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = d->tree->indexAt(pos);
        if (!index.isValid() || !d->menuFiller)
            return;
        QMenu menu(this);
        d->menuFiller(&menu, d->kind(index), d->id(index));
        if (menu.isEmpty())
            return;
        menu.exec(d->tree->viewport()->mapToGlobal(pos));
    });

    // Delete and F2 act on the current row, unless it is the Inbox or the Trash.
    d->keyFilter = new KeyFilter(d->tree, [this](int key, bool act) {
        const QModelIndex index = d->tree->currentIndex();
        if (!index.isValid())
            return false;
        const SidebarModel::Kind kind = d->kind(index);
        if (kind == SidebarModel::Kind::Inbox || kind == SidebarModel::Kind::Trash)
            return false;
        if (!act)
            return true;
        if (key == Qt::Key_F2)
            emit editRequested(kind, d->id(index));
        else
            emit removeRequested(kind, d->id(index));
        return true;
    });
    d->tree->installEventFilter(d->keyFilter);
}

Sidebar::~Sidebar()
{
    // The children outlive d, so their signals must not reach it.
    delete d->keyFilter;
    d->filter->disconnect(this);
    d->add->menu()->disconnect(this);
    d->tree->disconnect(this);
    d->sidebarModel->disconnect(this);
}

SidebarModel *Sidebar::model() const { return d->sidebarModel; }

SidebarTree *Sidebar::tree() const { return d->tree; }

void Sidebar::setShowClosedTasks(bool show)
{
    if (show == d->sidebarModel->showClosedTasks())
        return;
    d->sidebarModel->setShowClosedTasks(show);
    {
        const QSignalBlocker blocker(d->filter);
        d->filter->setChecked(show);
    }
    emit showClosedTasksChanged(show);
}

bool Sidebar::showClosedTasks() const { return d->sidebarModel->showClosedTasks(); }

// Expanding works in two steps, the reverse of collapsing: while a project is
// closed, the first press opens the projects; once they are all open, it
// opens every task.
void Sidebar::expandAll()
{
    using Kind = SidebarModel::Kind;
    if (d->anyCollapsed(Kind::Project)) {
        d->forEach(Kind::Project, {}, [this](const QModelIndex &project) { d->tree->expand(project); });
        return;
    }
    d->forEach(Kind::Task, {}, [this](const QModelIndex &task) { d->tree->expand(task); });
}

// Collapsing works in two steps: while a task is open, the first press closes
// the tasks; once they are all closed, it closes the projects.
void Sidebar::collapseAll()
{
    using Kind = SidebarModel::Kind;
    if (d->anyExpanded(Kind::Task)) {
        d->forEach(Kind::Task, {}, [this](const QModelIndex &task) { d->tree->collapse(task); });
        return;
    }
    d->forEach(Kind::Project, {}, [this](const QModelIndex &project) { d->tree->collapse(project); });
}

SidebarState Sidebar::state() const
{
    SidebarState state;
    state.collapsed = QStringList(d->collapsed.begin(), d->collapsed.end());
    state.expanded = QStringList(d->expanded.begin(), d->expanded.end());
    std::sort(state.collapsed.begin(), state.collapsed.end());
    std::sort(state.expanded.begin(), state.expanded.end());
    state.showClosedTasks = showClosedTasks();
    return state;
}

void Sidebar::setState(const SidebarState &state)
{
    d->collapsed = QSet<QString>(state.collapsed.begin(), state.collapsed.end());
    d->expanded = QSet<QString>(state.expanded.begin(), state.expanded.end());
    // A change of the filter resets the model, which applies the expansion.
    if (state.showClosedTasks != showClosedTasks())
        setShowClosedTasks(state.showClosedTasks);
    else
        d->applyExpansion({});
}

void Sidebar::reveal(const QString &id)
{
    const QModelIndex index = d->sidebarModel->indexOf(id);
    if (!index.isValid())
        return;
    for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
        d->tree->expand(parent);
    d->tree->setCurrentIndex(index);
    d->tree->scrollTo(index);
}

// The background follows the system's switch between light and dark. Qt
// tells of it with a PaletteChange, since the inherited colours change. The
// tree's colours follow it in SidebarTree::changeEvent(), and the tab group
// dots, which the model mixes from the application's palette, on repaint.
void Sidebar::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        applyBackground(this);
        if (d && d->tree)
            d->tree->viewport()->update();
    }
}

void Sidebar::setMenuFiller(MenuFiller filler) { d->menuFiller = std::move(filler); }

void Sidebar::setAddMenuFiller(MenuFiller filler) { d->addMenuFiller = std::move(filler); }

SidebarModel::Kind Sidebar::currentKind() const
{
    const QModelIndex index = d->tree->currentIndex();
    return index.isValid() ? d->kind(index) : SidebarModel::Kind::Inbox;
}

QString Sidebar::currentId() const
{
    const QModelIndex index = d->tree->currentIndex();
    return index.isValid() ? d->id(index) : QString();
}

} // namespace mirantepages
