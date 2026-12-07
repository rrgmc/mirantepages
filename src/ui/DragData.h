#pragma once

#include "ui/SidebarModel.h"

#include <QString>
#include <QStringList>

#include <optional>

class QMimeData;

namespace mirantepages {

// The MIME types of drags inside the app: a sidebar row, and Inbox entries.
// See docs/plans/m2-editing-and-sync.md#sidebar.
namespace dragdata {

QString rowMimeType();     // "application/x-mirantepages-row"
QString inboxMimeType();   // "application/x-mirantepages-inbox"

struct Row {
    SidebarModel::Kind kind = SidebarModel::Kind::Group;
    QString id;
};

// The caller owns the result.
QMimeData *makeRow(const Row &row);
QMimeData *makeInbox(const QStringList &entryIds);
// nullopt or empty when data holds no such drag, or a damaged one.
std::optional<Row> readRow(const QMimeData *data);
QStringList readInbox(const QMimeData *data);

} // namespace dragdata

} // namespace mirantepages
