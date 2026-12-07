#include "ui/DragData.h"

// T0 stubs. Task T4 implements these.

namespace mirantepages::dragdata {

QString rowMimeType() { return QStringLiteral("application/x-mirantepages-row"); }
QString inboxMimeType() { return QStringLiteral("application/x-mirantepages-inbox"); }
QMimeData *makeRow(const Row &) { return nullptr; }
QMimeData *makeInbox(const QStringList &) { return nullptr; }
std::optional<Row> readRow(const QMimeData *) { return std::nullopt; }
QStringList readInbox(const QMimeData *) { return {}; }

} // namespace mirantepages::dragdata
