// Adapted from mirante-core src/core/FolderWatcher.cpp.
#include "core/FolderWatcher.h"

// T0 stubs. Task T1 implements these.

namespace mirantepages {

struct FolderWatcher::Private {
};

FolderWatcher::FolderWatcher(const QString &, OwnWriteCheck, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
}
FolderWatcher::~FolderWatcher() = default;

void FolderWatcher::setDelay(int) {}
void FolderWatcher::start() {}
void FolderWatcher::stop() {}

} // namespace mirantepages
