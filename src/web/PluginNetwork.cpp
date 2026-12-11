#include "web/PluginNetwork.h"

#include <QHash>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSet>
#include <QSslError>
#include <QTimer>

namespace mirantepages {

namespace {

const QString kNetwork = QStringLiteral("network");
const QString kTimeout = QStringLiteral("timeout");
const QString kTooLarge = QStringLiteral("tooLarge");
const QString kRateLimited = QStringLiteral("rateLimited");

// The answer's headers as the browser's Headers.get() gives them: names in
// lower case, a name given more than once joined with ", ", in the order
// first seen.
QList<std::pair<QByteArray, QByteArray>> answerHeaders(const QNetworkReply *reply)
{
    QList<std::pair<QByteArray, QByteArray>> headers;
    QHash<QByteArray, qsizetype> index;
    for (const auto &[rawName, value] : reply->rawHeaderPairs()) {
        const QByteArray name = rawName.toLower();
        if (const auto it = index.constFind(name); it != index.cend()) {
            headers[*it].second += ", " + value;
        } else {
            index.insert(name, headers.size());
            headers.append({name, value});
        }
    }
    return headers;
}

FetchAnswer tooLarge()
{
    FetchAnswer answer;
    answer.code = kTooLarge;
    answer.message = PluginNetwork::tr("The answer is larger than 10 MB.");
    return answer;
}

} // namespace

// One fetch, from fetch() until its callback runs or it is cancelled. It
// moves from waiting, to running, to delivering; cancel() and the
// destructor find it in any of the three.
struct FetchJob {
    QString pluginId;
    QStringList hosts;
    plugins::FetchRequest request;   // the current one, after redirects
    QObject *owner = nullptr;        // compared only: it may be gone
    std::function<void(const FetchAnswer &)> done;
    QNetworkReply *reply = nullptr;
    QTimer *timer = nullptr;
    QByteArray body;
    QString sslError;   // the first certificate error of the current reply
    int redirects = 0;
};

using JobPtr = std::shared_ptr<FetchJob>;

struct PluginNetwork::Private {
    struct Queue {
        QList<JobPtr> running;
        QList<JobPtr> waiting;
    };

    QString userAgent;
    plugins::FetchPolicy policy;
    std::unique_ptr<QNetworkAccessManager> manager;
    QHash<QString, Queue> queues;
    // Answers made but not yet delivered: callbacks run on a later turn of
    // the event loop, never inside fetch() or a reply's signal.
    QList<JobPtr> delivering;
    // Owners whose destroyed signal is connected, once each.
    QSet<QObject *> watched;
    PluginNetwork *q = nullptr;

    void start(const JobPtr &job);
    void send(const JobPtr &job);
    void onHeaders(const JobPtr &job);
    void onData(const JobPtr &job);
    void onFinished(const JobPtr &job);
    // Ends a running job: stops it, delivers answer later, and starts the
    // next one waiting.
    void finish(const JobPtr &job, FetchAnswer answer);
    void deliver(const JobPtr &job, FetchAnswer answer);
    void startWaiting(const QString &pluginId);
    void stop(FetchJob &job);
    void dropReply(FetchJob &job);
};

PluginNetwork::PluginNetwork(QString userAgent, QObject *parent)
    : PluginNetwork(std::move(userAgent), plugins::FetchPolicy{}, parent)
{
}

PluginNetwork::PluginNetwork(QString userAgent, plugins::FetchPolicy policy, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->userAgent = std::move(userAgent);
    d->policy = std::move(policy);
    // No cache is set, so none is used. The manager's cookie jar stays
    // empty: every request leaves cookies to be loaded and saved by hand,
    // and nothing does.
    d->manager = std::make_unique<QNetworkAccessManager>();
}

PluginNetwork::~PluginNetwork()
{
    // Queued deliveries die with this object, as their context; replies and
    // timers are stopped without a signal reaching us.
    for (auto &queue : d->queues) {
        for (const JobPtr &job : std::as_const(queue.running))
            d->stop(*job);
    }
    d->queues.clear();
    d->delivering.clear();
}

const plugins::FetchPolicy &PluginNetwork::policy() const { return d->policy; }

void PluginNetwork::fetch(const QString &pluginId, const QStringList &hosts, plugins::FetchRequest request,
                          QObject *owner, std::function<void(const FetchAnswer &)> done)
{
    auto job = std::make_shared<FetchJob>();
    job->pluginId = pluginId;
    job->hosts = hosts;
    job->request = std::move(request);
    job->owner = owner;
    job->done = std::move(done);

    if (owner && !d->watched.contains(owner)) {
        d->watched.insert(owner);
        connect(owner, &QObject::destroyed, this, [this, owner] {
            d->watched.remove(owner);
            cancel(owner);
        });
    }

    Private::Queue &queue = d->queues[pluginId];
    if (queue.running.size() < plugins::kMaxFetchRunning) {
        queue.running.append(job);
        d->start(job);
    } else if (queue.waiting.size() >= plugins::kMaxFetchWaiting) {
        FetchAnswer answer;
        answer.code = kRateLimited;
        answer.message = tr("Too many requests are waiting.");
        d->deliver(job, std::move(answer));
    } else {
        queue.waiting.append(job);
    }
}

void PluginNetwork::cancel(QObject *owner)
{
    if (!owner)
        return;
    d->delivering.removeIf([owner](const JobPtr &job) { return job->owner == owner; });
    QStringList freed;
    for (auto it = d->queues.begin(); it != d->queues.end(); ++it) {
        it->waiting.removeIf([owner](const JobPtr &job) { return job->owner == owner; });
        const qsizetype removed = it->running.removeIf([this, owner](const JobPtr &job) {
            if (job->owner != owner)
                return false;
            d->stop(*job);
            return true;
        });
        if (removed > 0)
            freed.append(it.key());
    }
    for (const QString &pluginId : std::as_const(freed))
        d->startWaiting(pluginId);
}

int PluginNetwork::runningCount(const QString &pluginId) const
{
    const auto it = d->queues.constFind(pluginId);
    return it == d->queues.cend() ? 0 : int(it->running.size());
}

int PluginNetwork::waitingCount(const QString &pluginId) const
{
    const auto it = d->queues.constFind(pluginId);
    return it == d->queues.cend() ? 0 : int(it->waiting.size());
}

void PluginNetwork::Private::start(const JobPtr &job)
{
    // The timeout counts from leaving the queue, across redirects, to the
    // last byte: QNetworkRequest's transfer timeout only measures silence.
    job->timer = new QTimer(q);
    job->timer->setSingleShot(true);
    const std::weak_ptr<FetchJob> weak = job;
    QObject::connect(job->timer, &QTimer::timeout, q, [this, weak] {
        if (const JobPtr job = weak.lock()) {
            FetchAnswer answer;
            answer.code = kTimeout;
            answer.message = PluginNetwork::tr("The request took longer than %1 ms.").arg(job->request.timeoutMs);
            finish(job, std::move(answer));
        }
    });
    job->timer->start(job->request.timeoutMs);
    send(job);
}

void PluginNetwork::Private::send(const JobPtr &job)
{
    const plugins::FetchRequest &request = job->request;
    QNetworkRequest network(request.url);
    // Redirects go through PluginFetchRules, cookies and cache are off, and
    // credentials are never reused from another request.
    network.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    network.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    network.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    network.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    network.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    network.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    // The page may set its own User-Agent, which replaces this one.
    network.setRawHeader(QByteArrayLiteral("User-Agent"), userAgent.toUtf8());
    for (const auto &[name, value] : request.headers)
        network.setRawHeader(name, value);

    // get() and head() tell the manager what answer to expect: a HEAD sent
    // as a custom verb would wait for a body its Content-Length announces.
    QNetworkReply *reply = nullptr;
    if (request.method == "GET")
        reply = manager->get(network);
    else if (request.method == "HEAD")
        reply = manager->head(network);
    else if (request.hasBody || request.method != "DELETE")
        reply = manager->sendCustomRequest(network, request.method, request.body);
    else
        reply = manager->sendCustomRequest(network, request.method);
    job->reply = reply;
    job->body.clear();
    job->sslError.clear();

    const std::weak_ptr<FetchJob> weak = job;
    QObject::connect(reply, &QNetworkReply::metaDataChanged, q, [this, weak] {
        if (const JobPtr job = weak.lock())
            onHeaders(job);
    });
    QObject::connect(reply, &QIODevice::readyRead, q, [this, weak] {
        if (const JobPtr job = weak.lock())
            onData(job);
    });
    QObject::connect(reply, &QNetworkReply::sslErrors, q, [weak](const QList<QSslError> &errors) {
        // Never ignored: a certificate error fails the request.
        if (const JobPtr job = weak.lock(); job && job->sslError.isEmpty() && !errors.isEmpty())
            job->sslError = errors.first().errorString();
    });
    QObject::connect(reply, &QNetworkReply::finished, q, [this, weak] {
        if (const JobPtr job = weak.lock())
            onFinished(job);
    });
}

void PluginNetwork::Private::onHeaders(const JobPtr &job)
{
    // A HEAD answer's length is that of a body it does not send.
    if (job->request.method == "HEAD")
        return;
    bool ok = false;
    const qint64 length = job->reply->rawHeader(QByteArrayLiteral("Content-Length")).trimmed().toLongLong(&ok);
    if (ok && length > plugins::kMaxFetchAnswer)
        finish(job, tooLarge());
}

void PluginNetwork::Private::onData(const JobPtr &job)
{
    job->body += job->reply->readAll();
    if (job->body.size() > plugins::kMaxFetchAnswer)
        finish(job, tooLarge());
}

void PluginNetwork::Private::onFinished(const JobPtr &job)
{
    QNetworkReply *reply = job->reply;
    job->body += reply->readAll();
    if (job->body.size() > plugins::kMaxFetchAnswer) {
        finish(job, tooLarge());
        return;
    }

    const QVariant statusValue = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    // A status of 400 and up resolves with the error Qt maps it to, so a
    // 404 is an answer. Any other error came after the status line and cut
    // the body short or spoiled it: one of the connection or a proxy's
    // (below 200), a failed decompression (ProtocolFailure, whatever the
    // status), or a malformed chunked body (in the 3xx range). Qt 6.10
    // keeps the first error, so a status of 400 and up hides a failed
    // decompression of its body.
    const QNetworkReply::NetworkError replyError = reply->error();
    const bool transferFailed =
        replyError != QNetworkReply::NoError
        && (statusValue.toInt() < 400 || replyError == QNetworkReply::ProtocolFailure || replyError < 200);
    if (!statusValue.isValid() || transferFailed) {
        FetchAnswer answer;
        answer.code = kNetwork;
        answer.message = job->sslError.isEmpty() ? reply->errorString() : job->sslError;
        finish(job, std::move(answer));
        return;
    }
    const int status = statusValue.toInt();

    const QByteArray location = reply->rawHeader(QByteArrayLiteral("Location"));
    if (plugins::isFollowedRedirect(status) && !location.isEmpty()) {
        if (job->redirects >= plugins::kMaxFetchRedirects) {
            FetchAnswer answer;
            answer.code = kNetwork;
            answer.message = PluginNetwork::tr("Too many redirects.");
            finish(job, std::move(answer));
            return;
        }
        // The server's address may be raw UTF-8 rather than encoded.
        const QUrl target(QString::fromUtf8(location));
        plugins::FetchCheck next =
            plugins::followRedirect(job->request, status, target, job->hosts, policy);
        if (!next.code.isEmpty()) {
            FetchAnswer answer;
            answer.code = next.code;
            answer.message = next.message;
            finish(job, std::move(answer));
            return;
        }
        ++job->redirects;
        dropReply(*job);
        job->request = std::move(*next.request);
        send(job);
        return;
    }

    FetchAnswer answer;
    answer.status = status;
    answer.url = job->request.url;
    answer.headers = answerHeaders(reply);
    answer.body = std::move(job->body);
    finish(job, std::move(answer));
}

void PluginNetwork::Private::finish(const JobPtr &job, FetchAnswer answer)
{
    stop(*job);
    const QString pluginId = job->pluginId;
    auto it = queues.find(pluginId);
    if (it == queues.end() || !it->running.removeOne(job))
        return;   // already finished or cancelled
    deliver(job, std::move(answer));
    startWaiting(pluginId);
}

void PluginNetwork::Private::deliver(const JobPtr &job, FetchAnswer answer)
{
    delivering.append(job);
    QMetaObject::invokeMethod(
        q,
        [this, job, answer = std::move(answer)] {
            // Cancelled in between: its owner went away or asked.
            if (!delivering.removeOne(job))
                return;
            const std::function<void(const FetchAnswer &)> done = std::move(job->done);
            // The callback may destroy the owner, or this object: touch
            // nothing of ours after it.
            if (done)
                done(answer);
        },
        Qt::QueuedConnection);
}

void PluginNetwork::Private::startWaiting(const QString &pluginId)
{
    auto it = queues.find(pluginId);
    if (it == queues.end())
        return;
    while (it->running.size() < plugins::kMaxFetchRunning && !it->waiting.isEmpty()) {
        JobPtr job = it->waiting.takeFirst();
        it->running.append(job);
        start(job);
    }
    if (it->running.isEmpty() && it->waiting.isEmpty())
        queues.erase(it);
}

void PluginNetwork::Private::stop(FetchJob &job)
{
    if (job.timer) {
        job.timer->stop();
        job.timer->disconnect(q);
        job.timer->deleteLater();
        job.timer = nullptr;
    }
    dropReply(job);
}

void PluginNetwork::Private::dropReply(FetchJob &job)
{
    if (!job.reply)
        return;
    // Disconnected first, so abort()'s finished signal reaches nothing and
    // no second answer can follow.
    job.reply->disconnect(q);
    if (job.reply->isRunning())
        job.reply->abort();
    job.reply->deleteLater();
    job.reply = nullptr;
}

} // namespace mirantepages
