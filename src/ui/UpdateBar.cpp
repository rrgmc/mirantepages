#include "ui/UpdateBar.h"

#include "Version.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QDesktopServices>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QToolButton>

namespace mirantepages {

namespace {

// How much of the highlight colour is mixed into the window colour.
constexpr qreal kTintStrength = 0.15;

} // namespace

struct UpdateBar::Private {
    UpdateBar *q = nullptr;
    QLabel *label = nullptr;
    QPushButton *download = nullptr;
    QPushButton *whatsNew = nullptr;
    QString version;
    QUrl downloadUrl;
    QUrl releaseUrl;
    std::function<void(const QUrl &)> openUrl = [](const QUrl &url) { QDesktopServices::openUrl(url); };

    // Set only when the colour changes, since setting the palette sends
    // another PaletteChange.
    void tint()
    {
        const QPalette base = QApplication::palette();
        const QColor fill =
            tints::mix(base.color(QPalette::Window), base.color(QPalette::Highlight), kTintStrength);
        if (q->palette().color(QPalette::Window) == fill)
            return;
        QPalette palette = q->palette();
        palette.setColor(QPalette::Window, fill);
        q->setPalette(palette);
    }
};

UpdateBar::UpdateBar(QWidget *parent) : QFrame(parent), d(std::make_unique<Private>())
{
    d->q = this;
    setObjectName(QStringLiteral("updateBar"));
    setFrameShape(QFrame::NoFrame);
    setBackgroundRole(QPalette::Window);
    setAutoFillBackground(true);
    d->tint();

    d->label = new QLabel(this);
    d->label->setObjectName(QStringLiteral("updateText"));
    d->label->setWordWrap(true);
    d->label->setTextFormat(Qt::PlainText);

    d->download = new QPushButton(tr("Download"), this);
    d->download->setObjectName(QStringLiteral("updateDownload"));
    d->download->setAutoDefault(false);
    connect(d->download, &QPushButton::clicked, this, [this] { d->openUrl(d->downloadUrl); });

    d->whatsNew = new QPushButton(tr("What's New"), this);
    d->whatsNew->setObjectName(QStringLiteral("updateWhatsNew"));
    d->whatsNew->setAutoDefault(false);
    connect(d->whatsNew, &QPushButton::clicked, this, [this] { d->openUrl(d->releaseUrl); });

    auto *skip = new QPushButton(tr("Skip This Version"), this);
    skip->setObjectName(QStringLiteral("updateSkip"));
    skip->setAutoDefault(false);
    connect(skip, &QPushButton::clicked, this, [this] {
        hide();
        emit skipRequested(d->version);
    });

    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("updateClose"));
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Hide this message"));
    close->setAutoRaise(true);
    connect(close, &QToolButton::clicked, this, &QWidget::hide);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 4, 4);
    layout->addWidget(d->label, 1);
    layout->addWidget(d->download);
    layout->addWidget(d->whatsNew);
    layout->addWidget(skip);
    layout->addWidget(close);
    hide();
}

UpdateBar::~UpdateBar() = default;

void UpdateBar::showUpdate(const UpdateChecks::Update &update)
{
    d->version = update.version;
    d->releaseUrl = update.url;
    d->downloadUrl = update.asset ? update.asset->url : update.url;
    d->label->setText(tr("%1 %2 is out.").arg(QStringLiteral(MP_APP_NAME), update.version));
    d->download->setToolTip(update.asset ? update.asset->name : tr("The release page"));
    // Without a package for this system, Download opens the release page
    // already.
    d->whatsNew->setVisible(update.asset.has_value());
    show();
}

QString UpdateBar::text() const { return d->label->text(); }

QString UpdateBar::version() const { return d->version; }

QUrl UpdateBar::downloadUrl() const { return d->downloadUrl; }

QUrl UpdateBar::releaseUrl() const { return d->releaseUrl; }

void UpdateBar::setUrlOpener(std::function<void(const QUrl &)> opener) { d->openUrl = std::move(opener); }

void UpdateBar::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        d->tint();
}

} // namespace mirantepages
