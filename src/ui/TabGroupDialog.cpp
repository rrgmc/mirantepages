#include "ui/TabGroupDialog.h"

#include "ui/DialogHeight.h"
#include "ui/ProfileChooser.h"
#include "ui/TabGroupColourChooser.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

namespace mirantepages {

struct TabGroupDialog::Private
{
    TabGroup tabGroup;
    QLineEdit *name = nullptr;
    TabGroupColourChooser *colours = nullptr;
    ProfileChooser *profile = nullptr;   // only when profiles are given
    QLabel *message = nullptr;   // why OK was refused
};

TabGroupDialog::TabGroupDialog(const TabGroup &tabGroup, const std::vector<Profile> &profiles,
                               const QString &inheritedText, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->tabGroup = tabGroup;

    setWindowTitle(tabGroup.name.isEmpty() ? tr("New tab group") : tr("Edit tab group"));
    resize(480, 160);

    d->name = new QLineEdit(tabGroup.name, this);
    d->name->setObjectName(QStringLiteral("name"));

    // The colour keeps an unknown name until the user chooses another.
    d->colours = new TabGroupColourChooser(this);
    d->colours->setObjectName(QStringLiteral("colour"));
    d->colours->setColour(tabGroup.colour);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), d->name);
    form->addRow(tr("Colour:"), d->colours);
    if (!profiles.empty()) {
        d->profile = new ProfileChooser(profiles, inheritedText, this);
        d->profile->setObjectName(QStringLiteral("profile"));
        d->profile->setProfile(tabGroup.profile);
        form->addRow(tr("Profile:"), d->profile);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &TabGroupDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    d->name->setFocus();
    // Wrapped text, such as the message shown later, keeps its room.
    fitHeightToWidth(this);
}

TabGroupDialog::~TabGroupDialog() = default;

TabGroup TabGroupDialog::value() const
{
    TabGroup tabGroup = d->tabGroup;
    tabGroup.name = d->name->text().trimmed();
    tabGroup.colour = d->colours->colour();
    if (d->profile)
        tabGroup.profile = d->profile->profile();
    return tabGroup;
}

void TabGroupDialog::setName(const QString &name) { d->name->setText(name); }
void TabGroupDialog::setColour(const QString &colour) { d->colours->setColour(colour); }

void TabGroupDialog::accept()
{
    if (d->name->text().trimmed().isEmpty()) {
        d->message->setText(tr("Enter a name."));
        d->message->show();
        d->name->setFocus();
        return;
    }
    QDialog::accept();
}

void TabGroupDialog::setProfile(const QString &id)
{
    if (d->profile)
        d->profile->setProfile(id);
}

} // namespace mirantepages
