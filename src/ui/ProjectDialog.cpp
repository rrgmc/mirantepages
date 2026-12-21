// Adapted from mirante-core src/ui/ProjectDialog.cpp.
#include "ui/ProjectDialog.h"

#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/DialogHeight.h"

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

struct ProjectDialog::Private
{
    Project project;
    QLineEdit *name = nullptr;
    QComboBox *group = nullptr;
    QLabel *message = nullptr;   // why OK was refused
};

ProjectDialog::ProjectDialog(const Project &project, const Model &model, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->project = project;

    setWindowTitle(project.name.isEmpty() ? tr("New project") : tr("Edit project"));
    resize(480, 160);

    d->name = new QLineEdit(project.name, this);
    d->name->setObjectName(QStringLiteral("name"));

    // Every group, in sidebar order. A group that is not in the model, as
    // when it was removed elsewhere, is kept until another is chosen.
    d->group = new QComboBox(this);
    d->group->setObjectName(QStringLiteral("group"));
    for (const Group *group : sorting::sortedGroups(model.groups()))
        d->group->addItem(group->name, group->id);
    if (!project.groupId.isEmpty() && d->group->findData(project.groupId) < 0)
        d->group->addItem(tr("(unknown group)"), project.groupId);
    selectData(d->group, project.groupId);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), d->name);
    form->addRow(tr("Group:"), d->group);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ProjectDialog::accept);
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

ProjectDialog::~ProjectDialog() = default;

Project ProjectDialog::value() const
{
    Project project = d->project;
    project.name = d->name->text().trimmed();
    const QVariant group = d->group->currentData();
    if (group.isValid())
        project.groupId = group.toString();
    return project;
}

void ProjectDialog::setName(const QString &name) { d->name->setText(name); }
void ProjectDialog::setGroupId(const QString &groupId) { selectData(d->group, groupId); }

void ProjectDialog::accept()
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
