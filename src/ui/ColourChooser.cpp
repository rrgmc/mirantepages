// Adapted from mirante-core src/ui/ColourChooser.cpp.
#include "ui/ColourChooser.h"

#include "core/GroupColours.h"
#include "platform/ActiveSpace.h"
#include "ui/ColourDot.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QColor>
#include <QColorDialog>
#include <QHBoxLayout>
#include <QToolButton>

namespace mirantepages {

struct ColourChooser::Private
{
    ColourChooser *q = nullptr;
    QStringList palette;
    QString colour;                       // empty for none
    QButtonGroup *swatches = nullptr;     // "None", the palette, then the custom swatch
    QToolButton *none = nullptr;          // only with allowNone
    QToolButton *customSwatch = nullptr;  // a colour outside the palette; hidden without one

    // The group colours stand out by themselves; other palettes may not.
    QIcon dot(const QString &swatchColour) const
    {
        return palette == groupcolours::palette() ? colourDot(QColor(swatchColour))
                                                  : outlinedColourDot(QColor(swatchColour));
    }

    QToolButton *swatch(const QString &swatchColour, const QString &objectName)
    {
        auto *button = new QToolButton(q);
        button->setObjectName(objectName);
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setIconSize(QSize(20, 20));
        button->setIcon(dot(swatchColour));
        button->setToolTip(swatchColour);
        button->setProperty("colour", swatchColour);
        return button;
    }

    // Checks the swatch of the colour. A colour outside the palette gets the
    // custom swatch.
    void show()
    {
        if (colour.isEmpty()) {
            customSwatch->hide();
            if (none)
                none->setChecked(true);
            return;
        }
        const bool custom = !palette.contains(colour);
        if (custom) {
            customSwatch->setIcon(dot(colour));
            customSwatch->setToolTip(colour);
            customSwatch->setProperty("colour", colour);
        }
        customSwatch->setVisible(custom);
        const QList<QAbstractButton *> buttons = swatches->buttons();
        for (QAbstractButton *button : buttons) {
            if (button != none && button->property("colour").toString() == colour
                && (button == customSwatch) == custom)
                button->setChecked(true);
        }
    }

    void choose(const QString &chosen)
    {
        if (chosen.isEmpty() ? !none : !groupcolours::isValid(chosen))
            return;
        colour = chosen.toLower();
        show();
        emit q->colourChosen(colour);
    }
};

ColourChooser::ColourChooser(bool allowNone, const QString &dialogTitle, QWidget *parent)
    : ColourChooser(allowNone, dialogTitle, groupcolours::palette(), parent)
{
}

ColourChooser::ColourChooser(bool allowNone, const QString &dialogTitle, const QStringList &palette, QWidget *parent)
    : QWidget(parent)
    , d(std::make_unique<Private>())
{
    d->q = this;
    d->palette = palette;
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(2);
    d->swatches = new QButtonGroup(this);
    d->swatches->setExclusive(true);
    if (allowNone) {
        d->none = new QToolButton(this);
        d->none->setObjectName(QStringLiteral("noColour"));
        d->none->setCheckable(true);
        d->none->setAutoRaise(true);
        d->none->setText(tr("None"));
        d->swatches->addButton(d->none);
        row->addWidget(d->none);
    }
    for (int i = 0; i < int(palette.size()); ++i) {
        QToolButton *button = d->swatch(palette.at(i), QStringLiteral("colourSwatch%1").arg(i));
        d->swatches->addButton(button);
        row->addWidget(button);
    }
    d->customSwatch = d->swatch(palette.front(), QStringLiteral("customColour"));
    d->swatches->addButton(d->customSwatch);
    row->addWidget(d->customSwatch);
    auto *other = new QToolButton(this);
    other->setObjectName(QStringLiteral("otherColour"));
    other->setText(tr("Other…"));
    other->setAutoRaise(true);
    row->addWidget(other);
    row->addStretch(1);

    connect(d->swatches, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
        d->choose(button == d->none ? QString() : button->property("colour").toString());
    });
    connect(other, &QToolButton::clicked, this, [this, dialogTitle] {
        const QColor initial(d->colour.isEmpty() ? d->palette.front() : d->colour);
        platform::showColourPanelOnActiveSpace();
        const QColor chosen = QColorDialog::getColor(initial, this, dialogTitle);
        if (chosen.isValid())
            d->choose(chosen.name());
    });
    d->show();
}

ColourChooser::~ColourChooser() = default;

QString ColourChooser::colour() const { return d->colour; }

void ColourChooser::setColour(const QString &colour)
{
    if (colour.isEmpty() ? !d->none : !groupcolours::isValid(colour))
        return;
    d->colour = colour.toLower();
    d->show();
}

} // namespace mirantepages
