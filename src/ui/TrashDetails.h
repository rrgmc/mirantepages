#pragma once

#include <QDialog>
#include <QString>

namespace mirantepages {

class Model;

// What a project or task in the trash held, as plain text, so the user can
// see what it was about without restoring it or opening its pages: its name,
// where it was, when it was deleted, then its tasks, tab groups and pages,
// each page with its address. A note shows its first line. Empty for an id
// that is neither. See docs/ui.md#trash.
QString trashDetailsText(const Model &model, const QString &id);

// A dialog that shows trashDetailsText() in a read-only text field, which
// can be selected and copied, with a Close button. It shows the text as it
// was when made.
class TrashDetailsDialog : public QDialog {
    Q_OBJECT
public:
    TrashDetailsDialog(const Model &model, const QString &id, QWidget *parent = nullptr);
    QString text() const;   // for tests

private:
    QString m_text;
};

} // namespace mirantepages
