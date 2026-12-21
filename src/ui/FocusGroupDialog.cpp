#include "ui/FocusGroupDialog.h"

#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/DialogHeight.h"
#include "ui/TabGroupColourChooser.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

void selectData(QComboBox *combo, const QVariant &data)
{
    const int index = combo->findData(data);
    if (index >= 0)
        combo->setCurrentIndex(index);
}

} // namespace

struct FocusGroupDialog::Private
{
    FocusGroup focusGroup;
    QLineEdit *name = nullptr;
    TabGroupColourChooser *colours = nullptr;
    QComboBox *group = nullptr;
    QLabel *message = nullptr;   // why OK was refused
};

FocusGroupDialog::FocusGroupDialog(const FocusGroup &focusGroup, const Model &model, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->focusGroup = focusGroup;

    setWindowTitle(focusGroup.name.isEmpty() ? tr("New focus tab group") : tr("Edit focus tab group"));
    resize(480, 170);

    d->name = new QLineEdit(focusGroup.name, this);
    d->name->setObjectName(QStringLiteral("name"));

    // The colour keeps an unknown name until the user chooses another.
    d->colours = new TabGroupColourChooser(this);
    d->colours->setObjectName(QStringLiteral("colour"));
    d->colours->setColour(focusGroup.colour);

    // "No group" shows only with All Groups. A group that is not in the
    // model, as from a newer computer, is kept until another is chosen.
    d->group = new QComboBox(this);
    d->group->setObjectName(QStringLiteral("group"));
    d->group->addItem(tr("No group (All Groups only)"), QString());
    for (const Group *group : sorting::sortedGroups(model.groups()))
        d->group->addItem(group->name, group->id);
    if (!focusGroup.group.isEmpty() && d->group->findData(focusGroup.group) < 0)
        d->group->addItem(tr("(unknown group)"), focusGroup.group);
    selectData(d->group, focusGroup.group);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), d->name);
    form->addRow(tr("Colour:"), d->colours);
    form->addRow(tr("Group:"), d->group);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &FocusGroupDialog::accept);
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

FocusGroupDialog::~FocusGroupDialog() = default;

FocusGroup FocusGroupDialog::value() const
{
    FocusGroup focusGroup = d->focusGroup;
    focusGroup.name = d->name->text().trimmed();
    focusGroup.colour = d->colours->colour();
    focusGroup.group = d->group->currentData().toString();
    return focusGroup;
}

void FocusGroupDialog::setName(const QString &name) { d->name->setText(name); }
void FocusGroupDialog::setColour(const QString &colour) { d->colours->setColour(colour); }
void FocusGroupDialog::setGroup(const QString &groupId) { selectData(d->group, groupId); }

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
