#pragma once

#include "ui/SidebarModel.h"

#include <QString>
#include <QStringList>

#include <optional>
#include <utility>

class QMimeData;

namespace mirantepages {

// The MIME types of drags inside the app: a sidebar row, and Inbox entries.
// See docs/plans/m2-editing-and-sync.md#sidebar.
namespace dragdata {

QString rowMimeType();     // "application/x-mirantepages-row"
QString inboxMimeType();   // "application/x-mirantepages-inbox"

// A row, or several rows of one kind, such as the selected tabs of a tab
// strip: id is the first, and more holds the others, in order. FocusItem rows
// name their focus tab group in parentId; it is empty for other rows.
struct Row {
    Row() = default;
    Row(SidebarModel::Kind kind, QString id, QStringList more = {}, QString parentId = {})
        : kind(kind), id(std::move(id)), more(std::move(more)), parentId(std::move(parentId))
    {
    }

    SidebarModel::Kind kind = SidebarModel::Kind::Group;
    QString id;
    QStringList more;
    QString parentId;

    QStringList ids() const { return QStringList{id} + more; }
};

// The caller owns the result.
QMimeData *makeRow(const Row &row);
QMimeData *makeInbox(const QStringList &entryIds);
// nullopt or empty when data holds no such drag, or a damaged one.
std::optional<Row> readRow(const QMimeData *data);
QStringList readInbox(const QMimeData *data);

} // namespace dragdata

} // namespace mirantepages
