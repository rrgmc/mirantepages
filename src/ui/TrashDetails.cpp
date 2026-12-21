#include "ui/TrashDetails.h"

#include "core/Model.h"
#include "core/Sorting.h"
#include "ui/DisplayNames.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QLocale>
#include <QPlainTextEdit>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

// As the Trash list shows it: this computer's time zone, the short format.
QString localDateTime(const QString &trashedAt)
{
    const QDateTime when = QDateTime::fromString(trashedAt, Qt::ISODate);
    if (!when.isValid())
        return trashedAt;
    return QLocale().toString(when.toLocalTime(), QLocale::ShortFormat);
}

// The address of a page, else the first line of a note, else nothing.
QString itemDetail(const Item &item)
{
    const QString url = item.config.value(QStringLiteral("url")).toString();
    if (!url.isEmpty())
        return url;
    const QString text = item.config.value(QStringLiteral("text")).toString().trimmed();
    if (!text.isEmpty())
        return text.section(QLatin1Char('\n'), 0, 0).trimmed();
    return {};
}

// "1 page" or "3 pages"; there are no translation files yet, so %n plurals
// would show "(s)".
QString pagesText(int count)
{
    return count == 1 ? TrashDetailsDialog::tr("1 page") : TrashDetailsDialog::tr("%1 pages").arg(count);
}

QString tasksText(int count)
{
    return count == 1 ? TrashDetailsDialog::tr("1 task") : TrashDetailsDialog::tr("%1 tasks").arg(count);
}

void appendTask(QStringList &lines, const Task &task, const QString &indent)
{
    if (task.tabGroups.empty()) {
        lines << indent + TrashDetailsDialog::tr("No tab groups");
        return;
    }
    for (const TabGroup &tabGroup : task.tabGroups) {
        lines << indent
                     + TrashDetailsDialog::tr("%1 (%2)")
                           .arg(displaynames::tabGroupName(tabGroup), pagesText(int(tabGroup.items.size())));
        for (const Item &item : tabGroup.items) {
            const QString title = displaynames::itemTitle(item, nullptr);
            const QString detail = itemDetail(item);
            lines << indent + QStringLiteral("    • ")
                         + (detail.isEmpty() || detail == title ? title
                                                                : title + QStringLiteral(" — ") + detail);
        }
    }
}

std::vector<const Task *> sortedTasks(std::vector<const Task *> tasks)
{
    std::sort(tasks.begin(), tasks.end(), [](const Task *a, const Task *b) { return sorting::taskBefore(*a, *b); });
    return tasks;
}

} // namespace

QString trashDetailsText(const Model &model, const QString &id)
{
    QStringList lines;
    if (const Project *project = model.project(id)) {
        const Group *group = model.group(project->groupId);
        const auto tasks = sortedTasks(model.tasksOfProject(project->id));
        lines << TrashDetailsDialog::tr("Project: %1").arg(project->name);
        if (group)
            lines << TrashDetailsDialog::tr("Was in: %1").arg(group->name);
        if (project->isTrashed())
            lines << TrashDetailsDialog::tr("Deleted: %1").arg(localDateTime(project->trashedAt));
        lines << tasksText(int(tasks.size()));
        for (const Task *task : tasks) {
            lines << QString() << TrashDetailsDialog::tr("Task: %1").arg(task->title);
            appendTask(lines, *task, QStringLiteral("    "));
        }
        return lines.join(QLatin1Char('\n'));
    }
    if (const Task *task = model.task(id)) {
        const Project *project = model.project(task->projectId);
        const Group *group = project ? model.group(project->groupId) : nullptr;
        lines << TrashDetailsDialog::tr("Task: %1").arg(task->title);
        if (project && group)
            lines << TrashDetailsDialog::tr("Was in: %1").arg(group->name + QStringLiteral(" › ") + project->name);
        else if (project)
            lines << TrashDetailsDialog::tr("Was in: %1").arg(project->name);
        if (task->isTrashed())
            lines << TrashDetailsDialog::tr("Deleted: %1").arg(localDateTime(task->trashedAt));
        else if (project && project->isTrashed())
            lines << TrashDetailsDialog::tr("Deleted with its project: %1").arg(localDateTime(project->trashedAt));
        lines << QString();
        appendTask(lines, *task, QString());
        return lines.join(QLatin1Char('\n'));
    }
    return {};
}

TrashDetailsDialog::TrashDetailsDialog(const Model &model, const QString &id, QWidget *parent)
    : QDialog(parent), m_text(trashDetailsText(model, id))
{
    setObjectName(QStringLiteral("trashDetails"));
    QString name;
    if (const Project *project = model.project(id))
        name = project->name;
    else if (const Task *task = model.task(id))
        name = task->title;
    setWindowTitle(tr("Details of %1").arg(name));

    auto *text = new QPlainTextEdit(m_text, this);
    text->setObjectName(QStringLiteral("trashDetailsText"));
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::WidgetWidth);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(text, 1);
    layout->addWidget(buttons);
    resize(560, 420);
}

QString TrashDetailsDialog::text() const { return m_text; }

} // namespace mirantepages
