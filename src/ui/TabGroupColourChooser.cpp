#include "ui/TabGroupColourChooser.h"

#include "core/GroupColours.h"
#include "ui/ColourDot.h"
#include "ui/Tints.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QToolButton>

#include <functional>
#include <utility>

namespace mirantepages {

namespace {

// The name the user sees for a Chrome colour.
QString colourName(const QString &name)
{
    if (name == QLatin1String("grey"))
        return TabGroupColourChooser::tr("Grey");
    if (name == QLatin1String("blue"))
        return TabGroupColourChooser::tr("Blue");
    if (name == QLatin1String("red"))
        return TabGroupColourChooser::tr("Red");
    if (name == QLatin1String("yellow"))
        return TabGroupColourChooser::tr("Yellow");
    if (name == QLatin1String("green"))
        return TabGroupColourChooser::tr("Green");
    if (name == QLatin1String("pink"))
        return TabGroupColourChooser::tr("Pink");
    if (name == QLatin1String("purple"))
        return TabGroupColourChooser::tr("Purple");
    if (name == QLatin1String("cyan"))
        return TabGroupColourChooser::tr("Cyan");
    if (name == QLatin1String("orange"))
        return TabGroupColourChooser::tr("Orange");
    return name;
}

// Repaints the swatches when the palette changes, as between light and dark
// mode, since the Chrome colours differ between them.
class PaletteWatcher : public QObject
{
public:
    PaletteWatcher(QObject *parent, std::function<void()> changed)
        : QObject(parent)
        , m_changed(std::move(changed))
    {
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::PaletteChange)
            m_changed();
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void()> m_changed;
};

} // namespace

struct TabGroupColourChooser::Private
{
    TabGroupColourChooser *q = nullptr;
    QString colour;
    QButtonGroup *swatches = nullptr;   // in the order of tabgroupcolours::names()
    QObject *paletteWatcher = nullptr;

    void paintSwatches()
    {
        const QList<QAbstractButton *> buttons = swatches->buttons();
        for (QAbstractButton *button : buttons)
            button->setIcon(colourDot(tints::tabGroupColour(button->property("colour").toString(), q->palette())));
    }

    // Checks the swatch of the colour; an unknown name checks none.
    void show()
    {
        swatches->setExclusive(false);
        const QList<QAbstractButton *> buttons = swatches->buttons();
        for (QAbstractButton *button : buttons)
            button->setChecked(button->property("colour").toString() == colour);
        swatches->setExclusive(true);
    }
};

TabGroupColourChooser::TabGroupColourChooser(QWidget *parent)
    : QWidget(parent)
    , d(std::make_unique<Private>())
{
    d->q = this;
    d->colour = QStringLiteral("grey");
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(2);
    d->swatches = new QButtonGroup(this);
    d->swatches->setExclusive(true);
    for (const QString &name : tabgroupcolours::names()) {
        auto *button = new QToolButton(this);
        button->setObjectName(QStringLiteral("colour.") + name);
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setIconSize(QSize(20, 20));
        button->setToolTip(colourName(name));
        button->setAccessibleName(colourName(name));
        button->setProperty("colour", name);
        d->swatches->addButton(button);
        row->addWidget(button);
    }
    row->addStretch(1);
    d->paintSwatches();
    d->show();

    connect(d->swatches, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
        d->colour = button->property("colour").toString();
        d->show();
        emit colourChosen(d->colour);
    });
    d->paletteWatcher = new PaletteWatcher(this, [this] { d->paintSwatches(); });
    installEventFilter(d->paletteWatcher);
}

TabGroupColourChooser::~TabGroupColourChooser()
{
    // The watcher outlives d.
    removeEventFilter(d->paletteWatcher);
}

QString TabGroupColourChooser::colour() const { return d->colour; }

void TabGroupColourChooser::setColour(const QString &colour)
{
    d->colour = colour;
    d->show();
}

} // namespace mirantepages
