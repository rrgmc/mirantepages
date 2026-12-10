#include "web/PageUnloader.h"

#include <QTimer>

#include <algorithm>
#include <utility>

namespace mirantepages {

namespace {

constexpr int kDefaultDelay = 5 * 60 * 1000;

} // namespace

struct PageUnloader::Private {
    QTimer timer;
    int delay = kDefaultDelay;
    bool hidden = false;
    bool unloaded = false;

    void restart()
    {
        timer.stop();
        if (hidden && delay > 0)
            timer.start(delay);
    }
};

PageUnloader::PageUnloader(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    // Repeats while hidden: a page loaded after the first request, as by a
    // focus tab group that gained a tab from sync, unloads at a later one.
    connect(&d->timer, &QTimer::timeout, this, [this] {
        d->unloaded = true;
        emit unloadRequested();
    });
}

PageUnloader::~PageUnloader() = default;

void PageUnloader::setDelay(int ms)
{
    ms = std::max(0, ms);
    if (ms == d->delay)
        return;
    d->delay = ms;
    d->restart();
}

int PageUnloader::delay() const { return d->delay; }

void PageUnloader::setHidden(bool hidden)
{
    if (hidden == d->hidden)
        return;
    d->hidden = hidden;
    d->restart();
    if (!hidden && std::exchange(d->unloaded, false))
        emit resumed();
}

bool PageUnloader::isHidden() const { return d->hidden; }

bool PageUnloader::hasUnloaded() const { return d->unloaded; }

} // namespace mirantepages
