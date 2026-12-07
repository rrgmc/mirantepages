// Adapted from mirante-core src/items/ViewPool.cpp.
#include "web/ViewPool.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct ViewPool::Private {
    int limit = 12;
};

ViewPool::ViewPool(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
}

ViewPool::~ViewPool() = default;

void ViewPool::setLimit(int hiddenViews) { d->limit = hiddenViews; }

int ViewPool::limit() const { return d->limit; }

void ViewPool::add(QObject *, std::function<void()>) {}

void ViewPool::remove(QObject *) {}

void ViewPool::setVisible(QObject *, bool) {}

bool ViewPool::contains(QObject *) const { return false; }

int ViewPool::hiddenCount() const { return 0; }

bool ViewPool::isFull() const { return false; }

} // namespace mirantepages
