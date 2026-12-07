#include "ui/UndoBar.h"

#include "ui/Tints.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>

namespace mirantepages {

struct UndoBar::Private {
    QLabel *label = nullptr;
    QTimer timer;
};

UndoBar::UndoBar(QWidget *parent) : QFrame(parent), d(std::make_unique<Private>())
{
    // Dark text on amber, with no frame, like the main window's warning bar.
    setObjectName(QStringLiteral("undoBar"));
    setFrameShape(QFrame::NoFrame);
    setAutoFillBackground(true);
    QPalette colours = palette();
    colours.setColor(QPalette::Window, tints::problemFill());
    colours.setColor(QPalette::WindowText, tints::problemText());
    colours.setColor(QPalette::ButtonText, tints::problemText());
    setPalette(colours);

    d->label = new QLabel(this);
    d->label->setObjectName(QStringLiteral("undoText"));
    d->label->setWordWrap(true);
    d->label->setTextFormat(Qt::PlainText);

    auto *undo = new QPushButton(tr("Undo"), this);
    undo->setObjectName(QStringLiteral("undoButton"));
    undo->setAutoDefault(false);
    connect(undo, &QPushButton::clicked, this, [this] {
        d->timer.stop();
        hide();
        emit undoRequested();
    });

    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("undoClose"));
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Hide this message"));
    close->setAutoRaise(true);
    connect(close, &QToolButton::clicked, this, [this] {
        d->timer.stop();
        hide();
    });

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 4, 4);
    layout->addWidget(d->label, 1);
    layout->addWidget(undo);
    layout->addWidget(close);

    d->timer.setSingleShot(true);
    d->timer.setInterval(10000);
    connect(&d->timer, &QTimer::timeout, this, &QWidget::hide);
    hide();
}

UndoBar::~UndoBar() = default;

void UndoBar::showMessage(const QString &text)
{
    d->label->setText(text);
    show();
    d->timer.start();
}

QString UndoBar::text() const { return d->label->text(); }

void UndoBar::setTimeout(int ms) { d->timer.setInterval(ms); }

} // namespace mirantepages
