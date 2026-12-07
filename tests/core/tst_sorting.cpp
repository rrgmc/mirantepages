// Adapted from mirante-core tests/core/tst_sorting.cpp.
//
// Tests the order of groups, projects and tasks: by order, then name or title
// ignoring case, then id, whatever the input order. Trashed projects and
// tasks are left out; closed tasks only when asked.
#include "core/Sorting.h"

#include <QStringList>
#include <QTest>

#include <algorithm>
#include <vector>

using namespace mirantepages;

namespace {

Group makeGroup(const QString &id, int order, const QString &name)
{
    Group group;
    group.id = id;
    group.order = order;
    group.name = name;
    return group;
}

Project makeProject(const QString &id, int order, const QString &name, bool trashed = false)
{
    Project project;
    project.id = id;
    project.order = order;
    project.name = name;
    if (trashed)
        project.trashedAt = QStringLiteral("2026-01-01T00:00:00Z");
    return project;
}

Task makeTask(const QString &id, int order, const QString &title, TaskState state = TaskState::Active,
              bool trashed = false)
{
    Task task;
    task.id = id;
    task.order = order;
    task.title = title;
    task.state = state;
    if (trashed)
        task.trashedAt = QStringLiteral("2026-01-01T00:00:00Z");
    return task;
}

template <typename T>
std::vector<const T *> pointers(const std::vector<T> &list)
{
    std::vector<const T *> result;
    for (const T &entry : list)
        result.push_back(&entry);
    return result;
}

template <typename T>
QStringList ids(const std::vector<const T *> &list)
{
    QStringList result;
    for (const T *entry : list)
        result.append(entry->id);
    return result;
}

} // namespace

class TestSorting : public QObject {
    Q_OBJECT

private slots:
    void groupsByOrderNameAndId()
    {
        // Order first; then name ignoring case; then id.
        const std::vector<Group> groups{
            makeGroup(QStringLiteral("g5"), 2, QStringLiteral("A")),
            makeGroup(QStringLiteral("g4"), 1, QStringLiteral("beta")),
            makeGroup(QStringLiteral("g3"), 1, QStringLiteral("Alpha")),
            makeGroup(QStringLiteral("g2"), 1, QStringLiteral("alpha")),
            makeGroup(QStringLiteral("g1"), 0, QStringLiteral("Zed")),
        };
        const QStringList expected{QStringLiteral("g1"), QStringLiteral("g2"), QStringLiteral("g3"),
                                   QStringLiteral("g4"), QStringLiteral("g5")};
        std::vector<const Group *> input = pointers(groups);
        QCOMPARE(ids(sorting::sortedGroups(input)), expected);

        // Input order does not matter.
        std::reverse(input.begin(), input.end());
        QCOMPARE(ids(sorting::sortedGroups(input)), expected);
        std::rotate(input.begin(), input.begin() + 2, input.end());
        QCOMPARE(ids(sorting::sortedGroups(input)), expected);

        QVERIFY(sorting::groupBefore(groups.at(4), groups.at(0)));
        QVERIFY(!sorting::groupBefore(groups.at(0), groups.at(4)));
        QVERIFY(!sorting::groupBefore(groups.at(0), groups.at(0)));
    }

    void projectsByOrderNameAndId()
    {
        const std::vector<Project> projects{
            makeProject(QStringLiteral("p4"), 5, QStringLiteral("a")),
            makeProject(QStringLiteral("p3"), 0, QStringLiteral("b")),
            makeProject(QStringLiteral("p2"), 0, QStringLiteral("B")),
            makeProject(QStringLiteral("p1"), 0, QStringLiteral("A")),
        };
        const QStringList expected{QStringLiteral("p1"), QStringLiteral("p2"), QStringLiteral("p3"),
                                   QStringLiteral("p4")};
        std::vector<const Project *> input = pointers(projects);
        QCOMPARE(ids(sorting::sortedProjects(input)), expected);
        std::reverse(input.begin(), input.end());
        QCOMPARE(ids(sorting::sortedProjects(input)), expected);
        QVERIFY(sorting::projectBefore(projects.at(3), projects.at(2)));
    }

    void tasksByOrderTitleAndId()
    {
        const std::vector<Task> tasks{
            makeTask(QStringLiteral("t4"), -1, QStringLiteral("z")),
            makeTask(QStringLiteral("t3"), 3, QStringLiteral("c")),
            makeTask(QStringLiteral("t2"), 3, QStringLiteral("C")),
            makeTask(QStringLiteral("t1"), 3, QStringLiteral("b")),
        };
        const QStringList expected{QStringLiteral("t4"), QStringLiteral("t1"), QStringLiteral("t2"),
                                   QStringLiteral("t3")};
        std::vector<const Task *> input = pointers(tasks);
        QCOMPARE(ids(sorting::sortedTasks(input, false)), expected);
        std::reverse(input.begin(), input.end());
        QCOMPARE(ids(sorting::sortedTasks(input, false)), expected);
        QVERIFY(sorting::taskBefore(tasks.at(0), tasks.at(3)));
    }

    void trashedProjectsLeftOut()
    {
        const std::vector<Project> projects{
            makeProject(QStringLiteral("p1"), 0, QStringLiteral("a")),
            makeProject(QStringLiteral("p2"), 0, QStringLiteral("b"), true),
        };
        std::vector<const Project *> input = pointers(projects);
        input.push_back(nullptr);
        QCOMPARE(ids(sorting::sortedProjects(input)), QStringList{QStringLiteral("p1")});
    }

    void trashedTasksLeftOut()
    {
        const std::vector<Task> tasks{
            makeTask(QStringLiteral("t1"), 0, QStringLiteral("a")),
            makeTask(QStringLiteral("t2"), 0, QStringLiteral("b"), TaskState::Active, true),
            makeTask(QStringLiteral("t3"), 0, QStringLiteral("c"), TaskState::Done, true),
        };
        std::vector<const Task *> input = pointers(tasks);
        input.push_back(nullptr);
        QCOMPARE(ids(sorting::sortedTasks(input, false)), QStringList{QStringLiteral("t1")});
        QCOMPARE(ids(sorting::sortedTasks(input, true)), QStringList{QStringLiteral("t1")});
    }

    void closedTasksHiddenAndShownOnRequest()
    {
        const std::vector<Task> tasks{
            makeTask(QStringLiteral("t1"), 0, QStringLiteral("a"), TaskState::Archived),
            makeTask(QStringLiteral("t2"), 0, QStringLiteral("b"), TaskState::Active),
            makeTask(QStringLiteral("t3"), 0, QStringLiteral("c"), TaskState::Done),
        };
        const std::vector<const Task *> input = pointers(tasks);
        QCOMPARE(ids(sorting::sortedTasks(input, false)), QStringList{QStringLiteral("t2")});
        // Shown in their place, among the active ones.
        QCOMPARE(ids(sorting::sortedTasks(input, true)),
                 (QStringList{QStringLiteral("t1"), QStringLiteral("t2"), QStringLiteral("t3")}));
    }

    void emptyInput()
    {
        QVERIFY(sorting::sortedGroups({}).empty());
        QVERIFY(sorting::sortedProjects({}).empty());
        QVERIFY(sorting::sortedTasks({}, true).empty());
    }
};

QTEST_GUILESS_MAIN(TestSorting)
#include "tst_sorting.moc"
