#include "ui/TabLoader.h"

#include "kinds/ItemView.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct TabLoader::Private {
};

TabLoader::TabLoader(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
}

TabLoader::~TabLoader() = default;

void TabLoader::setAtOnce(int) {}

void TabLoader::setFull(std::function<bool()>) {}

void TabLoader::start(const QList<ItemView *> &) {}

void TabLoader::stop() {}

bool TabLoader::isRunning() const { return false; }

} // namespace mirantepages
