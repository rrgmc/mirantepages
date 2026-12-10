#include "ui/PluginNoticeBar.h"

#include "ui/Tints.h"

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QToolButton>

namespace mirantepages {

namespace {

// How much of the highlight colour is mixed into the window colour, as
// UpdateBar does: a notice, not a warning.
constexpr qreal kTintStrength = 0.15;

} // namespace

struct PluginNoticeBar::Private {
    PluginNoticeBar *q = nullptr;
    QLabel *label = nullptr;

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

PluginNoticeBar::PluginNoticeBar(QWidget *parent) : QFrame(parent), d(std::make_unique<Private>())
{
    d->q = this;
    setObjectName(QStringLiteral("pluginNoticeBar"));
    setFrameShape(QFrame::NoFrame);
    setBackgroundRole(QPalette::Window);
    setAutoFillBackground(true);
    d->tint();

    // The names come from the synced workspace file: plain text only.
    d->label = new QLabel(this);
    d->label->setObjectName(QStringLiteral("pluginNoticeText"));
    d->label->setWordWrap(true);
    d->label->setTextFormat(Qt::PlainText);

    auto *plugins = new QPushButton(tr("Plugins…"), this);
    plugins->setObjectName(QStringLiteral("pluginNoticePlugins"));
    plugins->setAutoDefault(false);
    connect(plugins, &QPushButton::clicked, this, &PluginNoticeBar::pluginsRequested);

    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("pluginNoticeClose"));
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Hide this message"));
    close->setAutoRaise(true);
    connect(close, &QToolButton::clicked, this, &QWidget::hide);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 4, 4);
    layout->addWidget(d->label, 1);
    layout->addWidget(plugins);
    layout->addWidget(close);
    hide();
}

PluginNoticeBar::~PluginNoticeBar() = default;

void PluginNoticeBar::showFor(const std::vector<PluginLibrary::WorkspaceUse> &uses)
{
    QStringList names;
    for (const PluginLibrary::WorkspaceUse &use : uses) {
        if (use.state != PluginLibrary::UseState::Installed)
            names << use.entry.name;
    }
    if (names.isEmpty()) {
        d->label->clear();
        hide();
        return;
    }
    d->label->setText(tr("This workspace uses plugins that are missing or out of date on this computer: %1.")
                          .arg(names.join(QStringLiteral(", "))));
    show();
}

QString PluginNoticeBar::text() const { return d->label->text(); }

void PluginNoticeBar::changeEvent(QEvent *event)
{
    QFrame::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        d->tint();
}

} // namespace mirantepages
