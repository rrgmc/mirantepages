#include "core/Profiles.h"

#include "core/Model.h"

namespace mirantepages::profiles {

// Stubs from task T0 of the M3 plan.
const Profile *find(const Model &, const QString &) { return nullptr; }
QString name(const Model &, const QString &id) { return id; }
QString defaultProfile(const Model &) { return {}; }
QString ofGroup(const Model &, const QString &) { return {}; }
QString ofTabGroup(const Model &, const QString &) { return {}; }
QString ofItem(const Model &, const QString &) { return {}; }

} // namespace mirantepages::profiles
