// Stub from task T0. Task T3 implements it.
#include "core/GroupColours.h"

#include "core/Entities.h"
#include "core/Model.h"

namespace mirantepages {

namespace groupcolours {
const QStringList &palette()
{
    static const QStringList colours;
    return colours;
}
bool isValid(const QString &) { return false; }
QString fallback(const QString &) { return {}; }
QString of(const Group &) { return {}; }
QString ofTabGroup(const Model &, const QString &) { return {}; }
} // namespace groupcolours

namespace tabgroupcolours {
const QStringList &names()
{
    static const QStringList list;
    return list;
}
bool isKnown(const QString &) { return false; }
QString hex(const QString &, bool) { return {}; }
} // namespace tabgroupcolours

} // namespace mirantepages
