// Adapted from mirante-core src/ui/ProjectDialog.h.
#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

class Model;

// Creates or edits a project: its name and group. The group list holds every
// group in sidebar order. OK is refused while the name is empty.
class ProjectDialog : public QDialog {
    Q_OBJECT
public:
    ProjectDialog(const Project &project, const Model &model, QWidget *parent = nullptr);
    ~ProjectDialog() override;
    Project value() const;   // the edited fields; every other field as given
    void setName(const QString &name);         // for tests
    void setGroupId(const QString &groupId);   // for tests
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
