#include "kinds/web/BrowserOnlyView.h"

#include "kinds/ItemContext.h"
#include "kinds/web/CopyAddressButton.h"
#include "kinds/web/WordLineEdit.h"

#include <QAction>
#include <QFont>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// As ItemPlaceholder's labels: centred, wrapped, plain text and selectable.
// mp_kinds cannot include mp_ui, so the look is copied, as PluginPlaceholder
// copies it.
QLabel *addLabel(QVBoxLayout *layout, const QString &name)
{
    auto *label = new QLabel;
    label->setObjectName(name);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    return label;
}

} // namespace

struct BrowserOnlyView::Private {
    explicit Private(ItemContext &context)
        : context(context)
    {
    }

    BrowserOnlyView *q = nullptr;
    ItemContext &context;

    // The toolbar has no parent until the tab group view takes it, and the
    // view deletes it, wherever it is by then.
    QPointer<QWidget> toolbar;
    WordLineEdit *address = nullptr;
    CopyAddressButton *copyAddress = nullptr;
    QToolButton *browser = nullptr;

    QLabel *host = nullptr;
    QLabel *reason = nullptr;
    QPushButton *open = nullptr;
    QPushButton *chrome = nullptr;   // shown while the extension is connected
    QLabel *hint = nullptr;

    QUrl savedUrl() const
    {
        const QString text = context.config().value(QStringLiteral("url")).toString();
        return text.isEmpty() ? QUrl() : QUrl(text);
    }

    void build()
    {
        q->setObjectName(QStringLiteral("browserOnlyView"));
        auto *layout = new QVBoxLayout(q);
        layout->setContentsMargins(24, 24, 24, 24);
        layout->addStretch(1);
        host = addLabel(layout, QStringLiteral("browserOnlyHost"));
        QFont font = host->font();
        font.setBold(true);
        font.setPointSizeF(font.pointSizeF() * 1.25);
        host->setFont(font);
        reason = addLabel(layout, QStringLiteral("browserOnlyReason"));
        reason->setText(tr("This page opens only in the browser."));

        open = new QPushButton(tr("Open in Browser"), q);
        open->setObjectName(QStringLiteral("browserOnlyOpen"));
        open->setAutoDefault(false);
        chrome = new QPushButton(tr("Open in Chrome"), q);
        chrome->setObjectName(QStringLiteral("browserOnlyChrome"));
        chrome->setAutoDefault(false);
        auto *row = new QHBoxLayout;
        row->addStretch(1);
        row->addWidget(open);
        row->addWidget(chrome);
        row->addStretch(1);
        layout->addSpacing(8);
        layout->addLayout(row);
        layout->addSpacing(8);

        hint = addLabel(layout, QStringLiteral("browserOnlyHint"));
        hint->setText(tr("To show it here, turn off Open Only in Browser in the tab's menu."));
        hint->setEnabled(false);
        layout->addStretch(1);

        QObject::connect(open, &QPushButton::clicked, q, [this] { openInBrowser(); });
        QObject::connect(chrome, &QPushButton::clicked, q, [this] { openInChrome(); });
        buildToolbar();
    }

    void buildToolbar()
    {
        toolbar = new QWidget;
        toolbar->setObjectName(QStringLiteral("webToolbar"));

        address = new WordLineEdit(toolbar);
        address->setObjectName(QStringLiteral("address"));
        address->setReadOnly(true);
        copyAddress = new CopyAddressButton(context, [this] { return savedUrl(); }, toolbar);

        const QKeySequence keys(Qt::CTRL | Qt::SHIFT | Qt::Key_O);
        browser = new QToolButton(toolbar);
        browser->setObjectName(QStringLiteral("browserButton"));
        browser->setText(tr("Open in Browser"));
        browser->setToolTip(
            QStringLiteral("%1 (%2)").arg(tr("Open in Browser"), keys.toString(QKeySequence::NativeText)));
        browser->setAutoRaise(true);
        browser->setIcon(context.lineIcon(QStringLiteral("browser")));

        auto *layout = new QHBoxLayout(toolbar);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);
        layout->addWidget(address, 1);
        layout->addWidget(copyAddress);
        layout->addWidget(browser);

        QObject::connect(browser, &QToolButton::clicked, q, [this] { openInBrowser(); });

        // On the view and on its toolbar, so it works while the focus is in
        // either, and only in this tab.
        auto *action = new QAction(q);
        action->setObjectName(QStringLiteral("openInBrowserAction"));
        action->setShortcut(keys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        q->addAction(action);
        toolbar->addAction(action);
        QObject::connect(action, &QAction::triggered, q, [this] { openInBrowser(); });
    }

    void update()
    {
        const QUrl url = savedUrl();
        QString hostText = url.host();
        if (hostText.startsWith(QLatin1String("www."), Qt::CaseInsensitive))
            hostText.remove(0, 4);
        host->setText(hostText.isEmpty() ? url.toDisplayString() : hostText);
        host->setVisible(!host->text().isEmpty());
        address->setText(url.toDisplayString());
        open->setEnabled(!url.isEmpty());
        chrome->setEnabled(!url.isEmpty());
        copyAddress->setEnabled(!url.isEmpty());
        browser->setEnabled(!url.isEmpty());
        updateChrome();
    }

    // The extension connects and disconnects at any time: the button follows
    // it each time the view shows.
    void updateChrome() { chrome->setVisible(context.canOpenInChrome()); }

    void openInChrome()
    {
        const QUrl url = savedUrl();
        if (!url.isEmpty() && context.canOpenInChrome())
            context.openInChrome({url});
    }

    void openInBrowser()
    {
        const QUrl url = savedUrl();
        if (!url.isEmpty())
            context.openInBrowser({url});
    }
};

BrowserOnlyView::BrowserOnlyView(ItemContext &context, QWidget *parent)
    : ItemView(parent), d(std::make_unique<Private>(context))
{
    d->q = this;
    d->build();
    d->update();
}

BrowserOnlyView::~BrowserOnlyView() { delete d->toolbar.data(); }

QWidget *BrowserOnlyView::toolbar() const { return d->toolbar; }

void BrowserOnlyView::showEvent(QShowEvent *event)
{
    d->updateChrome();
    ItemView::showEvent(event);
}

void BrowserOnlyView::configChanged() { d->update(); }

QUrl BrowserOnlyView::currentUrl() const { return d->savedUrl(); }

void BrowserOnlyView::focusBody() { d->open->setFocus(Qt::ShortcutFocusReason); }

QLabel *BrowserOnlyView::hostLabel() const { return d->host; }

QAbstractButton *BrowserOnlyView::openButton() const { return d->open; }

QAbstractButton *BrowserOnlyView::chromeButton() const { return d->chrome; }

QLineEdit *BrowserOnlyView::addressField() const { return d->address; }

} // namespace mirantepages
