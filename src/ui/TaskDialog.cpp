// Adapted from mirante-core src/ui/TaskDialog.cpp.
#include "ui/TaskDialog.h"

#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/ColourChooser.h"
#include "ui/DialogHeight.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

void selectData(QComboBox *combo, const QVariant &data)
{
    const int index = combo->findData(data);
    if (index >= 0)
        combo->setCurrentIndex(index);
}

} // namespace

struct TaskDialog::Private
{
    Task task;
    QLineEdit *title = nullptr;
    QComboBox *project = nullptr;
    QComboBox *state = nullptr;
    ColourChooser *colours = nullptr;
    QLabel *message = nullptr;   // why OK was refused

    // Every group in sidebar order, each followed by its projects in sidebar
    // order. Group rows are headings that cannot be chosen.
    void fillProjects(const Model &model)
    {
        auto *items = qobject_cast<QStandardItemModel *>(project->model());
        for (const Group *group : sorting::sortedGroups(model.groups())) {
            project->addItem(group->name);
            if (items)
                items->item(project->count() - 1)->setFlags(Qt::NoItemFlags);
            std::vector<const Project *> projects = model.projectsOfGroup(group->id);
            std::sort(projects.begin(), projects.end(),
                      [](const Project *a, const Project *b) { return sorting::projectBefore(*a, *b); });
            // Projects in the trash are left out, except the task's own.
            for (const Project *p : projects) {
                if (!p->isTrashed() || p->id == task.projectId)
                    project->addItem(QStringLiteral("    ") + p->name, p->id);
            }
        }
    }
};

TaskDialog::TaskDialog(const Task &task, const Model &model, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->task = task;

    setWindowTitle(task.title.isEmpty() ? tr("New task") : tr("Edit task"));
    resize(480, 180);

    d->title = new QLineEdit(task.title, this);
    d->title->setObjectName(QStringLiteral("title"));

    d->project = new QComboBox(this);
    d->project->setObjectName(QStringLiteral("project"));
    d->fillProjects(model);
    if (d->project->findData(task.projectId) < 0 && !task.projectId.isEmpty())
        d->project->addItem(tr("(unknown project)"), task.projectId);
    selectData(d->project, task.projectId);
    if (d->project->currentIndex() >= 0 && !d->project->currentData().isValid()) {
        // A heading is selected: choose the first project instead.
        for (int i = 0; i < d->project->count(); ++i) {
            if (d->project->itemData(i).isValid()) {
                d->project->setCurrentIndex(i);
                break;
            }
        }
    }

    d->state = new QComboBox(this);
    d->state->setObjectName(QStringLiteral("state"));
    d->state->addItem(tr("Active"), int(TaskState::Active));
    d->state->addItem(tr("Done"), int(TaskState::Done));
    d->state->addItem(tr("Archived"), int(TaskState::Archived));
    selectData(d->state, int(task.state));

    // The colour: None, the palette, a swatch for a colour outside it, and
    // "Other…". An invalid stored colour shows as None.
    d->colours = new ColourChooser(true, tr("Task colour"), this);
    d->colours->setObjectName(QStringLiteral("colour"));
    d->colours->setColour(groupcolours::isValid(task.colour) ? task.colour : QString());
    auto *colourHelp = new QLabel(tr("A task with a colour shows it as a square in the sidebar and the breadcrumb."),
                                  this);
    colourHelp->setWordWrap(true);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *form = new QFormLayout;
    form->addRow(tr("Title:"), d->title);
    form->addRow(tr("Project:"), d->project);
    form->addRow(tr("State:"), d->state);
    form->addRow(tr("Colour:"), d->colours);
    form->addRow(QString(), colourHelp);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &TaskDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    d->title->setFocus();
    // Wrapped text, such as the message shown later, keeps its room.
    fitHeightToWidth(this);
}

TaskDialog::~TaskDialog() = default;

Task TaskDialog::value() const
{
    Task task = d->task;
    task.title = d->title->text().trimmed();
    const QVariant project = d->project->currentData();
    if (project.isValid())
        task.projectId = project.toString();
    task.state = TaskState(d->state->currentData().toInt());
    // An invalid stored colour is kept until the user chooses one.
    if (groupcolours::isValid(task.colour) || !d->colours->colour().isEmpty())
        task.colour = d->colours->colour();
    return task;
}

void TaskDialog::setTitle(const QString &title) { d->title->setText(title); }
void TaskDialog::setProjectId(const QString &projectId) { selectData(d->project, projectId); }
void TaskDialog::setState(TaskState state) { selectData(d->state, int(state)); }
void TaskDialog::setColour(const QString &colour) { d->colours->setColour(colour); }

void TaskDialog::accept()
{
    if (d->title->text().trimmed().isEmpty()) {
        d->message->setText(tr("Enter a title."));
        d->message->show();
        d->title->setFocus();
        return;
    }
    QDialog::accept();
}

} // namespace mirantepages
