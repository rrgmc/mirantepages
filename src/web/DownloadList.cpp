#include "web/DownloadList.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSaveFile>
#include <QTimer>
#include <QWebEngineDownloadRequest>
#include <QtDebug>

#include <algorithm>
#include <vector>

namespace mirantepages {

namespace {

// How long the speed is measured over before it is shown again.
constexpr qint64 kSpeedWindowMs = 1000;

QString stateName(DownloadList::State state)
{
    switch (state) {
    case DownloadList::State::Completed:
        return QStringLiteral("completed");
    case DownloadList::State::Failed:
        return QStringLiteral("failed");
    case DownloadList::State::InProgress:
    case DownloadList::State::Paused:
    case DownloadList::State::Cancelled:
        break;
    }
    // A download that still runs is kept as cancelled: once the app stops,
    // it cannot go on.
    return QStringLiteral("cancelled");
}

DownloadList::State stateFromName(const QString &name)
{
    if (name == QLatin1String("completed"))
        return DownloadList::State::Completed;
    if (name == QLatin1String("failed"))
        return DownloadList::State::Failed;
    return DownloadList::State::Cancelled;
}

bool isActive(DownloadList::State state)
{
    return state == DownloadList::State::InProgress || state == DownloadList::State::Paused;
}

} // namespace

struct DownloadList::Private {
    DownloadList *q = nullptr;
    QString file;

    struct Item {
        Entry entry;
        QPointer<QWebEngineDownloadRequest> request;   // only for downloads of this run
        QElapsedTimer sampleTimer;
        qint64 sampleBytes = 0;
    };
    // Oldest first; entries() turns it round.
    std::vector<Item> items;
    int nextId = 1;
    bool sessionDownloads = false;
    QTimer ticker;

    Item *find(int id)
    {
        const auto it = std::find_if(items.begin(), items.end(), [id](const Item &item) { return item.entry.id == id; });
        return it == items.end() ? nullptr : &*it;
    }

    const Item *find(int id) const { return const_cast<Private *>(this)->find(id); }

    void load()
    {
        if (file.isEmpty())
            return;
        QFile in(file);
        if (!in.open(QIODevice::ReadOnly))
            return;
        const QJsonArray array = QJsonDocument::fromJson(in.readAll()).array();
        for (const QJsonValue &value : array) {
            const QJsonObject object = value.toObject();
            Item item;
            item.entry.id = nextId++;
            item.entry.url = QUrl(object.value(QLatin1String("url")).toString());
            item.entry.path = object.value(QLatin1String("path")).toString();
            item.entry.started = QDateTime::fromString(object.value(QLatin1String("started")).toString(), Qt::ISODate)
                                     .toLocalTime();
            item.entry.state = stateFromName(object.value(QLatin1String("state")).toString());
            item.entry.received = object.value(QLatin1String("received")).toInteger();
            item.entry.total = object.value(QLatin1String("total")).toInteger(-1);
            item.entry.failure = object.value(QLatin1String("failure")).toString();
            if (item.entry.path.isEmpty())
                continue;
            items.push_back(std::move(item));
        }
        trim();
    }

    void save() const
    {
        if (file.isEmpty())
            return;
        QJsonArray array;
        for (const Item &item : items) {
            const Entry &entry = item.entry;
            QJsonObject object{
                {QStringLiteral("url"), entry.url.toString()},
                {QStringLiteral("path"), entry.path},
                {QStringLiteral("started"), entry.started.toOffsetFromUtc(entry.started.offsetFromUtc()).toString(Qt::ISODate)},
                {QStringLiteral("state"), stateName(entry.state)},
                {QStringLiteral("received"), entry.received},
                {QStringLiteral("total"), entry.total},
            };
            if (!entry.failure.isEmpty())
                object.insert(QStringLiteral("failure"), entry.failure);
            array.append(object);
        }
        QDir().mkpath(QFileInfo(file).absolutePath());
        QSaveFile out(file);
        if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(array).toJson(QJsonDocument::Compact)) < 0
            || !out.commit())
            qWarning().noquote() << "Could not write the list of downloads to" << QDir::toNativeSeparators(file);
    }

    // Drops the oldest downloads that do not run, beyond kMaxKept.
    void trim()
    {
        auto excess = qsizetype(items.size()) - kMaxKept;
        for (auto it = items.begin(); excess > 0 && it != items.end();) {
            if (isActive(it->entry.state)) {
                ++it;
                continue;
            }
            const int id = it->entry.id;
            it = items.erase(it);
            --excess;
            emit q->removed(id);
        }
    }

    // Reads the request into its entry. Whether the state changed.
    bool update(Item &item)
    {
        QWebEngineDownloadRequest *request = item.request;
        if (!request)
            return false;
        Entry &entry = item.entry;
        const State before = entry.state;
        entry.received = request->receivedBytes();
        entry.total = request->totalBytes();
        entry.path = QDir(request->downloadDirectory()).filePath(request->downloadFileName());
        switch (request->state()) {
        case QWebEngineDownloadRequest::DownloadRequested:
        case QWebEngineDownloadRequest::DownloadInProgress:
            entry.state = request->isPaused() ? State::Paused : State::InProgress;
            break;
        case QWebEngineDownloadRequest::DownloadCompleted:
            entry.state = State::Completed;
            entry.total = entry.received;
            break;
        case QWebEngineDownloadRequest::DownloadCancelled:
            entry.state = State::Cancelled;
            break;
        case QWebEngineDownloadRequest::DownloadInterrupted:
            entry.state = State::Failed;
            entry.failure = request->interruptReasonString();
            break;
        }
        if (entry.state != State::Failed)
            entry.failure.clear();
        if (entry.state != State::InProgress)
            entry.bytesPerSecond = 0;
        return entry.state != before;
    }

    void measureSpeed(Item &item)
    {
        if (!item.sampleTimer.isValid()) {
            item.sampleTimer.start();
            item.sampleBytes = item.entry.received;
            return;
        }
        const qint64 elapsed = item.sampleTimer.elapsed();
        if (elapsed < kSpeedWindowMs)
            return;
        item.entry.bytesPerSecond = std::max<qint64>(0, (item.entry.received - item.sampleBytes) * 1000 / elapsed);
        item.sampleTimer.restart();
        item.sampleBytes = item.entry.received;
    }

    void follow(int id, QWebEngineDownloadRequest *request)
    {
        const auto onChange = [this, id](bool progress) {
            Item *item = find(id);
            if (!item)
                return;
            const bool stateChanged = update(*item);
            if (progress && item->entry.state == State::InProgress)
                measureSpeed(*item);
            if (stateChanged) {
                // A paused or resumed download measures its speed afresh.
                item->sampleTimer.invalidate();
                if (item->entry.state == State::InProgress)
                    measureSpeed(*item);
                save();
                updateTicker();
            }
            emit q->changed(id);
        };
        QObject::connect(request, &QWebEngineDownloadRequest::receivedBytesChanged, q, [onChange] { onChange(true); });
        QObject::connect(request, &QWebEngineDownloadRequest::totalBytesChanged, q, [onChange] { onChange(false); });
        QObject::connect(request, &QWebEngineDownloadRequest::stateChanged, q, [onChange] { onChange(false); });
        QObject::connect(request, &QWebEngineDownloadRequest::isPausedChanged, q, [onChange] { onChange(false); });
        QObject::connect(request, &QWebEngineDownloadRequest::downloadFileNameChanged, q, [onChange] { onChange(false); });
        QObject::connect(request, &QWebEngineDownloadRequest::isFinishedChanged, q, [onChange] { onChange(false); });
        // A profile that is cleared or removed deletes its downloads without
        // a last state change, so one that still ran is cancelled here.
        QObject::connect(request, &QObject::destroyed, q, [this, id] {
            Item *item = find(id);
            if (!item || !isActive(item->entry.state))
                return;
            item->entry.state = State::Cancelled;
            item->entry.bytesPerSecond = 0;
            save();
            emit q->changed(id);
            updateTicker();
        });
    }

    // While downloads run, the speed is measured every second, also when no
    // byte arrives, so a stalled download does not show its last speed.
    void updateTicker()
    {
        const bool any = std::any_of(items.begin(), items.end(),
                                     [](const Item &item) { return item.entry.state == State::InProgress; });
        if (any && !ticker.isActive())
            ticker.start();
        else if (!any)
            ticker.stop();
    }

    void tick()
    {
        for (Item &item : items) {
            if (item.entry.state != State::InProgress || !item.sampleTimer.isValid()
                || item.sampleTimer.elapsed() < kSpeedWindowMs)
                continue;
            measureSpeed(item);
            emit q->changed(item.entry.id);
        }
        updateTicker();
    }
};

DownloadList::DownloadList(const QString &file, QObject *parent) : QObject(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->file = file;
    d->ticker.setInterval(int(kSpeedWindowMs));
    connect(&d->ticker, &QTimer::timeout, this, [this] { d->tick(); });
    d->load();
}

DownloadList::~DownloadList()
{
    // The profiles may outlive the list, so their requests stop reaching it.
    for (const Private::Item &item : d->items) {
        if (item.request)
            disconnect(item.request.data(), nullptr, this, nullptr);
    }
}

void DownloadList::add(QWebEngineDownloadRequest *request)
{
    if (!request)
        return;
    Private::Item item;
    item.entry.id = d->nextId++;
    item.entry.url = request->url();
    item.entry.started = QDateTime::currentDateTime();
    item.request = request;
    d->update(item);
    const int id = item.entry.id;
    d->items.push_back(std::move(item));
    d->sessionDownloads = true;
    d->follow(id, request);
    // The oldest go first, so the window rebuilds once for the new one.
    d->trim();
    emit added(id);
    d->measureSpeed(d->items.back());
    d->updateTicker();
    d->save();
}

QList<DownloadList::Entry> DownloadList::entries() const
{
    QList<Entry> result;
    result.reserve(qsizetype(d->items.size()));
    for (auto it = d->items.rbegin(); it != d->items.rend(); ++it)
        result.append(it->entry);
    return result;
}

std::optional<DownloadList::Entry> DownloadList::entry(int id) const
{
    if (const Private::Item *item = d->find(id))
        return item->entry;
    return std::nullopt;
}

int DownloadList::activeCount() const
{
    return int(std::count_if(d->items.begin(), d->items.end(),
                             [](const Private::Item &item) { return isActive(item.entry.state); }));
}

bool DownloadList::hasSessionDownloads() const { return d->sessionDownloads; }

double DownloadList::activeProgress() const
{
    qint64 received = 0;
    qint64 total = 0;
    for (const Private::Item &item : d->items) {
        if (!isActive(item.entry.state) || item.entry.total <= 0)
            continue;
        received += item.entry.received;
        total += item.entry.total;
    }
    return total > 0 ? std::clamp(double(received) / double(total), 0.0, 1.0) : -1.0;
}

bool DownloadList::canResume(int id) const
{
    const Private::Item *item = d->find(id);
    // A failed download that Qt WebEngine cannot resume is finished.
    return item && item->request
        && (item->entry.state == State::Paused
            || (item->entry.state == State::Failed && !item->request->isFinished()));
}

void DownloadList::pause(int id)
{
    Private::Item *item = d->find(id);
    if (item && item->request && item->entry.state == State::InProgress)
        item->request->pause();
}

void DownloadList::resume(int id)
{
    if (!canResume(id))
        return;
    d->find(id)->request->resume();
}

void DownloadList::cancel(int id)
{
    Private::Item *item = d->find(id);
    if (item && item->request && isActive(item->entry.state))
        item->request->cancel();
}

void DownloadList::remove(int id)
{
    const auto it = std::find_if(d->items.begin(), d->items.end(),
                                 [id](const Private::Item &item) { return item.entry.id == id; });
    if (it == d->items.end())
        return;
    if (QWebEngineDownloadRequest *request = it->request) {
        disconnect(request, nullptr, this, nullptr);
        if (isActive(it->entry.state))
            request->cancel();
    }
    d->items.erase(it);
    emit removed(id);
    d->save();
}

void DownloadList::clear()
{
    QList<int> gone;
    for (auto it = d->items.begin(); it != d->items.end();) {
        if (isActive(it->entry.state)) {
            ++it;
            continue;
        }
        if (it->request)
            disconnect(it->request.data(), nullptr, this, nullptr);
        gone.append(it->entry.id);
        it = d->items.erase(it);
    }
    for (int id : std::as_const(gone))
        emit removed(id);
    d->save();
}

} // namespace mirantepages
