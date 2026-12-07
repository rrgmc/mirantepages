#include "ui/TabLoader.h"

#include "kinds/ItemView.h"

#include <QPointer>
#include <QTimer>
#include <QVariant>

#include <algorithm>

namespace mirantepages {

namespace {

// How long a load may hold its slot without reporting loadFinished().
constexpr int defaultTimeLimit = 30000;

// Tests set this dynamic property to a shorter time limit, in milliseconds.
const char *const timeLimitProperty = "timeLimit";

} // namespace

struct TabLoader::Private {
    // A load in progress, with what ends its wait.
    struct Loading {
        ItemView *raw = nullptr;
        QMetaObject::Connection finished;
        QMetaObject::Connection destroyed;
        QTimer *timer = nullptr;
    };

    TabLoader *q;
    int atOnce = 3;
    std::function<bool()> full;
    QList<QPointer<ItemView>> queue;
    QList<Loading> loading;
    bool running = false;
    bool pumping = false;

    explicit Private(TabLoader *q)
        : q(q)
    {
    }

    int timeLimit() const
    {
        bool ok = false;
        const int value = q->property(timeLimitProperty).toInt(&ok);
        return ok && value > 0 ? value : defaultTimeLimit;
    }

    void release(Loading &entry)
    {
        QObject::disconnect(entry.finished);
        QObject::disconnect(entry.destroyed);
        delete entry.timer;
        entry.timer = nullptr;
    }

    void clear()
    {
        for (Loading &entry : loading)
            release(entry);
        loading.clear();
        queue.clear();
    }

    // The next view that needs loading, or nullptr when none is left.
    ItemView *next()
    {
        while (!queue.isEmpty()) {
            ItemView *view = queue.takeFirst();
            if (view && view->isHeavy() && !view->isLoaded())
                return view;
        }
        return nullptr;
    }

    // Starts loads while slots are free. A load that ends at once, inside
    // load(), calls back into done(); the loop here then goes on.
    void pump()
    {
        if (pumping)
            return;
        pumping = true;
        while (running && int(loading.size()) < atOnce) {
            if (full && full()) {
                finish();
                break;
            }
            ItemView *view = next();
            if (!view) {
                if (loading.isEmpty())
                    finish();
                break;
            }
            start(view);
        }
        pumping = false;
    }

    void start(ItemView *view)
    {
        Loading entry;
        entry.raw = view;
        entry.finished = QObject::connect(view, &ItemView::loadFinished, q, [this, view] { done(view); });
        entry.destroyed = QObject::connect(view, &QObject::destroyed, q, [this, view] { done(view); });
        entry.timer = new QTimer(q);
        entry.timer->setSingleShot(true);
        QObject::connect(entry.timer, &QTimer::timeout, q, [this, view] { done(view); });
        entry.timer->start(timeLimit());
        loading.append(entry);
        view->load();
    }

    // Ends the wait for a view: it finished, it was deleted, or its time ran
    // out. Entries are found by address, since a deleted view's QPointer is
    // already null when destroyed() arrives.
    void done(ItemView *view)
    {
        const auto it = std::find_if(loading.begin(), loading.end(),
                                     [view](const Loading &entry) { return entry.raw == view; });
        if (it == loading.end())
            return;
        release(*it);
        loading.erase(it);
        pump();
    }

    void finish()
    {
        running = false;
        clear();
        emit q->finished();
    }
};

TabLoader::TabLoader(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(this))
{
}

TabLoader::~TabLoader() { d->clear(); }

void TabLoader::setAtOnce(int pages) { d->atOnce = std::max(1, pages); }

void TabLoader::setFull(std::function<bool()> full) { d->full = std::move(full); }

void TabLoader::start(const QList<ItemView *> &views)
{
    stop();
    for (ItemView *view : views)
        d->queue.append(view);
    d->running = true;
    d->pump();
}

void TabLoader::stop()
{
    d->running = false;
    d->clear();
}

bool TabLoader::isRunning() const { return d->running; }

} // namespace mirantepages
