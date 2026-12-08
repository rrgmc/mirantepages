#pragma once

#include <QStringList>
#include <QWidget>

#include <memory>

namespace mirantepages {

class EntityActions;
class Model;

// The trash, shown in the page area like the Inbox: trashed projects with their
// tasks, then trashed tasks whose project is not trashed. Columns: name,
// where ("Group › Project" or "Group"), trashed at. Buttons: Restore, Delete
// Permanently… and Empty Trash…. See decision 0025 and
// docs/plans/m2-editing-and-sync.md#trashview.
class TrashView : public QWidget {
    Q_OBJECT
public:
    TrashView(const Model &model, EntityActions &actions, QWidget *parent = nullptr);
    ~TrashView() override;
    QStringList shownIds() const;   // for tests: every row, depth first, in order
    void select(const QString &id); // for tests
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
