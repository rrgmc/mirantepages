#include "web/IconCache.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
IconCache::IconCache(const QString &folder)
    : m_folder(folder)
{
}

QIcon IconCache::icon(const QString &) const { return {}; }

void IconCache::store(const QString &, const QIcon &) {}

QString IconCache::fileName(const QString &host) { return host + QStringLiteral(".png"); }

} // namespace mirantepages
