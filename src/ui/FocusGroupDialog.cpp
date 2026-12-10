#include "ui/FocusGroupDialog.h"

#include "ui/TabGroupColourChooser.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

namespace mirantepages {

struct FocusGroupDialog::Private
{
    FocusGroup focusGroup;
    QLineEdit *name = nullptr;
    TabGroupColourChooser *colours = nullptr;
    QLabel *message = nullptr;   // why OK was refused
};

FocusGroupDialog::FocusGroupDialog(const FocusGroup &focusGroup, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->focusGroup = focusGroup;

    setWindowTitle(focusGroup.name.isEmpty() ? tr("New focus tab group") : tr("Edit focus tab group"));
    resize(480, 140);

    d->name = new QLineEdit(focusGroup.name, this);
    d->name->setObjectName(QStringLiteral("name"));

    // The colour keeps an unknown name until the user chooses another.
    d->colours = new TabGroupColourChooser(this);
    d->colours->setObjectName(QStringLiteral("colour"));
    d->colours->setColour(focusGroup.colour);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), d->name);
    form->addRow(tr("Colour:"), d->colours);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &FocusGroupDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    d->name->setFocus();
}

FocusGroupDialog::~FocusGroupDialog() = default;

FocusGroup FocusGroupDialog::value() const
{
    FocusGroup focusGroup = d->focusGroup;
    focusGroup.name = d->name->text().trimmed();
    focusGroup.colour = d->colours->colour();
    return focusGroup;
}

void FocusGroupDialog::setName(const QString &name) { d->name->setText(name); }
void FocusGroupDialog::setColour(const QString &colour) { d->colours->setColour(colour); }

void FocusGroupDialog::accept()
{
    if (d->name->text().trimmed().isEmpty()) {
        d->message->setText(tr("Enter a name."));
        d->message->show();
        d->name->setFocus();
        return;
    }
    QDialog::accept();
}

} // namespace mirantepages
