#pragma once

#include <QStringList>
#include <QWidget>

#include <memory>

namespace mirantepages {

class KindRegistry;
class Model;

// The Inbox entries: title, address, arrived, and "From", the suggested
// name. Several can be selected, moved, made into a tab group, deleted and
// dragged onto the sidebar. See docs/ui.md#inbox and
// docs/plans/m2-editing-and-sync.md#inboxview.
class InboxView : public QWidget {
    Q_OBJECT
public:
    InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~InboxView() override;
    int rowCount() const;
    QStringList selectedIds() const;               // in list order
    void setSelectedIds(const QStringList &ids);   // for tests
signals:
    void moveRequested(const QStringList &entryIds);          // Move to… (M)
    void newTabGroupRequested(const QStringList &entryIds);   // New Tab Group from Selection…
    void removeRequested(const QStringList &entryIds);        // Delete; Backspace on macOS
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
