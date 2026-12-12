#pragma once

#include <QStringList>
#include <QWidget>

#include <memory>

namespace mirantepages {

class GroupFilter;
class KindRegistry;
class Model;
struct PageServices;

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
    void setSelectedIds(const QStringList &ids);   // as links added to the Inbox are

    // Previews. Double-clicking an entry opens its page in a temporary tab
    // of the Inbox's own tab bar, whose first tab is the list. A preview
    // closes with its tab's close button, and is never saved. The window
    // gives the services; without them, double-clicking does nothing. While
    // a profile's data is cleared, its previews drop their pages and load
    // again when shown, as every preview does after the app stayed hidden;
    // when a profile is deleted, its previews close. See docs/ui.md#inbox.
    void setPageServices(PageServices *services);
    // Lists only the entries the filter shows; without one, every entry.
    // See docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);
    void preview(const QString &entryId);
    int previewCount() const;
signals:
    void moveRequested(const QStringList &entryIds);          // Move to… (M)
    void newTabGroupRequested(const QStringList &entryIds);   // New Tab Group from Selection…
    void removeRequested(const QStringList &entryIds);        // Delete; Backspace on macOS
protected:
    void showEvent(QShowEvent *event) override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
