// Adapted from mirante-core src/ui/GroupDialog.cpp.
#include "ui/GroupDialog.h"

#include "core/GroupColours.h"
#include "ui/ColourChooser.h"
#include "ui/DialogHeight.h"
#include "ui/ProfileChooser.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

namespace mirantepages {

struct GroupDialog::Private
{
    Group group;

    QLineEdit *name = nullptr;
    QLabel *message = nullptr;   // why OK was refused

    // The colour. chosenColour is empty until one is chosen in the dialog.
    QString chosenColour;
    ColourChooser *colours = nullptr;
    ProfileChooser *profile = nullptr;   // only when profiles are given

    QString shownColour() const
    {
        return chosenColour.isEmpty() ? groupcolours::of(group) : chosenColour;
    }

    void chooseColour(const QString &colour)
    {
        if (!groupcolours::isValid(colour))
            return;
        chosenColour = colour.toLower();
        colours->setColour(chosenColour);
    }
};

GroupDialog::GroupDialog(const Group &group, const std::vector<Profile> &profiles, const QString &inheritedText,
                         QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->group = group;
    setWindowTitle(group.name.isEmpty() ? tr("New group") : tr("Edit group"));
    resize(480, 200);

    d->name = new QLineEdit(group.name, this);
    d->name->setObjectName(QStringLiteral("name"));

    // The colour: the palette, a swatch for a colour outside it, and "Other…".
    d->colours = new ColourChooser(false, tr("Group colour"), this);
    d->colours->setObjectName(QStringLiteral("colour"));
    d->colours->setColour(d->shownColour());
    connect(d->colours, &ColourChooser::colourChosen, this,
            [this](const QString &colour) { d->chosenColour = colour; });
    auto *colourHelp = new QLabel(tr("The group's projects in the sidebar, and the tab strips of its tab groups, "
                                     "are tinted with this colour."),
                                  this);
    colourHelp->setWordWrap(true);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), d->name);
    form->addRow(tr("Colour:"), d->colours);
    form->addRow(QString(), colourHelp);
    if (!profiles.empty()) {
        d->profile = new ProfileChooser(profiles, inheritedText, this);
        d->profile->setObjectName(QStringLiteral("profile"));
        d->profile->setProfile(group.profile);
        form->addRow(tr("Profile:"), d->profile);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &GroupDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    // The dialog is never smaller than its content, the wrapped help included.
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    d->name->setFocus();
    // Wrapped text, such as the message shown later, keeps its room.
    fitHeightToWidth(this);
}

GroupDialog::~GroupDialog() = default;

Group GroupDialog::value() const
{
    Group group = d->group;
    group.name = d->name->text().trimmed();
    if (!d->chosenColour.isEmpty())
        group.colour = d->chosenColour;
    if (d->profile)
        group.profile = d->profile->profile();
    return group;
}

QString GroupDialog::colour() const { return d->shownColour(); }
void GroupDialog::setColour(const QString &colour) { d->chooseColour(colour); }
void GroupDialog::setName(const QString &name) { d->name->setText(name); }

void GroupDialog::accept()
{
    if (d->name->text().trimmed().isEmpty()) {
        d->message->setText(tr("Enter a name."));
        d->message->show();
        d->name->setFocus();
        return;
    }
    QDialog::accept();
}

void GroupDialog::setProfile(const QString &id)
{
    if (d->profile)
        d->profile->setProfile(id);
}

} // namespace mirantepages
