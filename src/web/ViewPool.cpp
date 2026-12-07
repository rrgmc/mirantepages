// Adapted from mirante-core src/items/ViewPool.cpp.
#include "web/ViewPool.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

constexpr int kDefaultLimit = 12;

} // namespace

struct ViewPool::Private {
    struct Entry {
        QObject *view = nullptr;
        std::function<void()> unload;
        bool visible = true;
        quint64 hiddenSince = 0;   // the clock value when it became hidden
        QMetaObject::Connection destroyed;
    };

    int limit = kDefaultLimit;
    std::vector<Entry> entries;
    // Counts up at each hide, so the order of hiding is exact even when two
    // views are hidden in the same millisecond.
    quint64 clock = 0;
    // True while unload callbacks run. A callback may call back into the
    // pool; the outer loop then does the unloading that is still needed.
    bool trimming = false;

    std::vector<Entry>::iterator find(QObject *view)
    {
        return std::find_if(entries.begin(), entries.end(), [view](const Entry &e) { return e.view == view; });
    }

    std::vector<Entry>::const_iterator find(QObject *view) const
    {
        return std::find_if(entries.begin(), entries.end(), [view](const Entry &e) { return e.view == view; });
    }

    int hiddenCount() const
    {
        return int(std::count_if(entries.begin(), entries.end(), [](const Entry &e) { return !e.visible; }));
    }

    void forget(std::vector<Entry>::iterator it)
    {
        QObject::disconnect(it->destroyed);
        entries.erase(it);
    }

    // Unloads the views hidden longest until no more are hidden than the
    // limit allows. Each is forgotten before its callback runs, so the
    // callback sees the pool without it.
    void trim()
    {
        if (trimming)
            return;
        trimming = true;
        while (hiddenCount() > limit) {
            auto oldest = entries.end();
            for (auto it = entries.begin(); it != entries.end(); ++it) {
                if (!it->visible && (oldest == entries.end() || it->hiddenSince < oldest->hiddenSince))
                    oldest = it;
            }
            std::function<void()> unload = std::move(oldest->unload);
            forget(oldest);
            if (unload)
                unload();
        }
        trimming = false;
    }
};

ViewPool::ViewPool(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
}

ViewPool::~ViewPool()
{
    for (const Private::Entry &entry : d->entries)
        QObject::disconnect(entry.destroyed);
}

void ViewPool::setLimit(int hiddenViews)
{
    d->limit = std::max(0, hiddenViews);
    d->trim();
}

int ViewPool::limit() const { return d->limit; }

void ViewPool::add(QObject *view, std::function<void()> unload)
{
    if (!view || d->find(view) != d->entries.end())
        return;
    Private::Entry entry;
    entry.view = view;
    entry.unload = std::move(unload);
    // A view deleted without calling remove is forgotten too, so the pool
    // never calls into a deleted view.
    entry.destroyed = connect(view, &QObject::destroyed, this, [this, view] { remove(view); });
    d->entries.push_back(std::move(entry));
}

void ViewPool::remove(QObject *view)
{
    auto it = d->find(view);
    if (it != d->entries.end())
        d->forget(it);
}

void ViewPool::setVisible(QObject *view, bool visible)
{
    auto it = d->find(view);
    if (it == d->entries.end() || it->visible == visible)
        return;
    it->visible = visible;
    if (!visible) {
        it->hiddenSince = ++d->clock;
        d->trim();
    }
}

bool ViewPool::contains(QObject *view) const { return d->find(view) != d->entries.end(); }

int ViewPool::hiddenCount() const { return d->hiddenCount(); }

bool ViewPool::isFull() const { return d->hiddenCount() >= d->limit; }

} // namespace mirantepages
