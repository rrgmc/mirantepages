// Stub from task T0. Task T2 implements it.
#include "core/Migrations.h"

namespace mirantepages::migrations {

bool migrate(FileKind kind, QJsonObject &json, QString *error) { return migrate(kind, json, {}, error); }

bool migrate(FileKind, QJsonObject &, const std::vector<Step> &, QString *) { return true; }

} // namespace mirantepages::migrations
