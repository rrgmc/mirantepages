#pragma once

#include "core/DeviceSettings.h"

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>

#include <vector>

namespace mirantepages {

class GroupFilter;
class KindRegistry;
class Model;

// The items of Recent's two tabs: the items changed last, and those opened
// last on this computer. See docs/ui.md#recent.
namespace recent {

// How many rows the Changed tab lists.
inline constexpr int maxChanged = 50;

struct Entry {
    QString itemId;
    QString tabGroupId;
    QString title;        // as the sidebar shows it
    QString address;      // the saved address; empty for an item without one
    QString where;        // "Group › Project › Task › Tab group"
    QDateTime when;       // changed or opened, in UTC
    bool closed = false;  // its task is done or archived
};

// The items of tab groups changed last, most recent first by
// edits::lastChanged(), then by id, at most maxChanged. Items whose task or
// project is in the trash are left out; items of done and archived tasks are
// included, closed. With a filter, only the items of the groups it shows.
std::vector<Entry> changed(const Model &model, const KindRegistry &kinds, const GroupFilter *filter = nullptr);
// The opened items in the list's order, leaving out those that are no longer
// in a tab group, or whose task or project is in the trash, and those the
// filter hides.
std::vector<Entry> opened(const Model &model, const KindRegistry &kinds, const std::vector<OpenedItem> &list,
                          const GroupFilter *filter = nullptr);

} // namespace recent

// The items opened on this computer in the open workspace, kept in
// DeviceSettings. The window records the item of every tab shown.
class RecentlyOpened : public QObject {
    Q_OBJECT
public:
    explicit RecentlyOpened(DeviceSettings &settings, QObject *parent = nullptr);

    // The workspace folder whose list this is; empty for none.
    void setWorkspace(const QString &workspaceDir);
    std::vector<OpenedItem> items() const;
    // Moves the item first, opened now. Nothing without a workspace.
    void record(const QString &itemId);
    void remove(const QStringList &itemIds);

signals:
    void changed();

private:
    DeviceSettings &m_settings;
    QString m_workspace;
};

} // namespace mirantepages
