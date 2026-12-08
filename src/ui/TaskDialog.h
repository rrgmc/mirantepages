// Adapted from mirante-core src/ui/TaskDialog.h.
#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

class Model;

// Creates or edits a task: title, project, state and an optional colour, with
// a ColourChooser that offers None. The project list holds
// every project not in the trash, under its group, in sidebar order, and the
// task's own project even if it is in the trash. OK is refused while the
// title is empty.
class TaskDialog : public QDialog {
    Q_OBJECT
public:
    TaskDialog(const Task &task, const Model &model, QWidget *parent = nullptr);
    ~TaskDialog() override;
    Task value() const;   // the edited fields; tab groups and every other field as given
    void setTitle(const QString &title);           // for tests
    void setProjectId(const QString &projectId);   // for tests
    void setState(TaskState state);                // for tests
    void setColour(const QString &colour);         // for tests; empty for none
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
