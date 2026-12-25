// Adapted from mirante-modules notes/NotesView.cpp.
#include "kinds/markdown/MarkdownView.h"

#include "kinds/ItemContext.h"
#include "kinds/markdown/MarkdownPreview.h"

#include <QAction>
#include <QButtonGroup>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QKeySequence>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

namespace mirantepages {

namespace {

const QString kText = QStringLiteral("text");

// How long the text waits after the last change before it is saved.
constexpr int kSaveDelayMs = 800;

// The editor. It tells the view when it loses the keyboard's focus.
class Editor : public QPlainTextEdit {
public:
    std::function<void()> focusLost;

    explicit Editor(QWidget *parent)
        : QPlainTextEdit(parent)
    {
        setObjectName(QStringLiteral("markdownEditor"));
        setFrameShape(QFrame::NoFrame);
        setTabChangesFocus(false);
    }

protected:
    void focusOutEvent(QFocusEvent *event) override
    {
        QPlainTextEdit::focusOutEvent(event);
        if (focusLost)
            focusLost();
    }
};

bool isWebLink(const QUrl &url)
{
    return url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https");
}

} // namespace

struct MarkdownView::Private {
    explicit Private(ItemContext &context)
        : context(context)
    {
    }

    MarkdownView *q = nullptr;
    ItemContext &context;

    // The toolbar has no parent until the tab group view takes it, and the
    // view deletes it, wherever it is by then.
    QPointer<QWidget> toolbar;
    QToolButton *editButton = nullptr;
    QToolButton *previewButton = nullptr;
    QStackedWidget *stack = nullptr;
    Editor *editor = nullptr;
    MarkdownPreview *preview = nullptr;
    QTimer saveTimer;
    bool unsaved = false;
    bool loading = false;   // the editor's text is being set, not typed

    QToolButton *makeModeButton(const QString &objectName, const QString &text)
    {
        auto *button = new QToolButton(toolbar);
        button->setObjectName(objectName);
        button->setText(text);
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setToolTip(tr("Switch between Edit and Preview (%1)")
                               .arg(QKeySequence(Qt::CTRL | Qt::Key_E).toString(QKeySequence::NativeText)));
        return button;
    }

    void build(const QString &text)
    {
        // The bar with the two modes.
        toolbar = new QWidget;
        toolbar->setObjectName(QStringLiteral("markdownToolbar"));
        editButton = makeModeButton(QStringLiteral("editButton"), tr("Edit"));
        previewButton = makeModeButton(QStringLiteral("previewButton"), tr("Preview"));
        auto *modes = new QButtonGroup(toolbar);
        modes->setExclusive(true);
        modes->addButton(editButton);
        modes->addButton(previewButton);
        auto *bar = new QHBoxLayout(toolbar);
        bar->setContentsMargins(0, 0, 0, 0);
        bar->setSpacing(2);
        bar->addWidget(editButton);
        bar->addWidget(previewButton);
        bar->addStretch(1);

        stack = new QStackedWidget(q);
        editor = new Editor(stack);
        // The preview loads nothing, so a note cannot call out or read a
        // local file. Web links open in temporary tabs; others do nothing.
        preview = new MarkdownPreview(stack);
        preview->setObjectName(QStringLiteral("markdownPreview"));
        preview->linkClicked = [this](const QUrl &link) {
            if (isWebLink(link))
                context.openTemporaryTab(link);
        };
        stack->addWidget(editor);
        stack->addWidget(preview);

        auto *layout = new QVBoxLayout(q);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(stack, 1);

        applyFontSize();

        saveTimer.setSingleShot(true);
        saveTimer.setInterval(kSaveDelayMs);
        QObject::connect(&saveTimer, &QTimer::timeout, q, [this] { save(); });

        editor->setPlainText(text);
        QObject::connect(editor, &QPlainTextEdit::textChanged, q, [this] {
            if (loading)
                return;
            unsaved = true;
            saveTimer.start();
        });
        editor->focusLost = [this] { save(); };

        QObject::connect(editButton, &QToolButton::clicked, q, [this] { showMode(false); });
        QObject::connect(previewButton, &QToolButton::clicked, q, [this] { showMode(true); });

        // On the view and its toolbar, and only while the focus is in one
        // of them, so each note keeps its own.
        auto *toggle = new QAction(q);
        toggle->setObjectName(QStringLiteral("toggleModeAction"));
        toggle->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
        toggle->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        q->addAction(toggle);
        toolbar->addAction(toggle);
        QObject::connect(toggle, &QAction::triggered, q, [this] {
            showMode(stack->currentWidget() == editor);
            focusMode();
        });

        showMode(!text.isEmpty());
    }

    // The text size from Settings, or the system's sizes, which can differ
    // for the editor's fixed-width font and the preview's.
    void applyFontSize()
    {
        const int points = context.markdownFontSize();
        QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        QFont text;   // resolves nothing, so the preview takes its parent's
        if (points > 0) {
            fixed.setPointSize(points);
            text.setPointSize(points);
        }
        editor->setFont(fixed);
        preview->setTextFont(text);
    }

    void showMode(bool showPreview)
    {
        if (showPreview) {
            save();
            preview->setMarkdownText(editor->toPlainText());
            stack->setCurrentWidget(preview);
        } else {
            stack->setCurrentWidget(editor);
        }
        editButton->setChecked(!showPreview);
        previewButton->setChecked(showPreview);
    }

    // Keeps the keyboard's focus in the view after a switch, so Ctrl+E
    // switches back.
    void focusMode() { stack->currentWidget()->setFocus(Qt::ShortcutFocusReason); }

    // Writes the text into the configuration, keeping its other keys. Empty
    // text removes the key.
    void save()
    {
        saveTimer.stop();
        if (!unsaved)
            return;
        unsaved = false;
        const QJsonObject stored = context.config();
        QJsonObject config = stored;
        const QString text = editor->toPlainText();
        if (text.isEmpty())
            config.remove(kText);
        else
            config.insert(kText, text);
        if (config != stored)
            context.updateConfig(config);
    }

    // A change of the text here or on another computer. An unsaved change
    // wins, and is saved later over it. The cursor and the scroll position
    // stay where they can.
    void takeChange()
    {
        if (unsaved)
            return;
        const QString text = context.config().value(kText).toString();
        if (text == editor->toPlainText())
            return;
        const int position = editor->textCursor().position();
        const int scroll = editor->verticalScrollBar()->value();
        loading = true;
        editor->setPlainText(text);
        loading = false;
        QTextCursor cursor = editor->textCursor();
        cursor.setPosition(std::min(position, int(text.size())));
        editor->setTextCursor(cursor);
        editor->verticalScrollBar()->setValue(scroll);
        if (stack->currentWidget() == preview)
            preview->setMarkdownText(text);
    }
};

MarkdownView::MarkdownView(ItemContext &context, QWidget *parent)
    : ItemView(parent), d(std::make_unique<Private>(context))
{
    d->q = this;
    d->build(context.config().value(kText).toString());
}

MarkdownView::~MarkdownView()
{
    // Hiding the view as it goes moves the focus away from the editor, after
    // d is gone.
    d->editor->focusLost = nullptr;
    QObject::disconnect(d->editor, nullptr, this, nullptr);
    d->save();
    delete d->toolbar.data();
}

QWidget *MarkdownView::toolbar() const { return d->toolbar; }

void MarkdownView::configChanged() { d->takeChange(); }

void MarkdownView::settingsChanged() { d->applyFontSize(); }

bool MarkdownView::isEditing() const { return d->stack->currentWidget() == d->editor; }

void MarkdownView::setEditing(bool editing) { d->showMode(!editing); }

void MarkdownView::savePending() { d->save(); }

void MarkdownView::focusBody() { d->focusMode(); }

QPlainTextEdit *MarkdownView::editor() const { return d->editor; }

QTextBrowser *MarkdownView::preview() const { return d->preview; }

} // namespace mirantepages
