// Adapted from mirante-core src/web/SingleInstance.cpp.
#include "web/SingleInstance.h"

#include <QDir>
#include <QLocalServer>

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
SingleInstance::SingleInstance(const QString &webDataFolder, QObject *parent)
    : QObject(parent), m_folder(webDataFolder), m_lock(QDir(webDataFolder).filePath(QStringLiteral(".lock")))
{
}

SingleInstance::~SingleInstance() = default;

bool SingleInstance::tryLock() { return true; }

bool SingleInstance::isLocked() const { return true; }

bool SingleInstance::heldElsewhere() const { return false; }

bool SingleInstance::handOver(const QString &, int) const { return false; }

QString SingleInstance::serverName(const QString &) { return QStringLiteral("mirantepages-"); }

void SingleInstance::acceptConnection() {}

} // namespace mirantepages
