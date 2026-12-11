#include "web/KeychainStore.h"

#include <qtkeychain/keychain.h>

namespace mirantepages {

namespace {

// Sets what every job shares, connects its end to done, and starts it.
// Job::start() runs the job on a later turn of the event loop, so done is
// never called before the caller returns. The job deletes itself after
// finished.
void run(QKeychain::Job *job, const QString &key, std::function<void(QKeychain::Job *)> onFinished)
{
    job->setAutoDelete(true);
    // Never keep a secret in a plain-text file when no key store is found.
    job->setInsecureFallback(false);
    job->setKey(key);
    QObject::connect(job, &QKeychain::Job::finished, job, std::move(onFinished));
    job->start();
}

// The result of a finished job, without its value.
SecretStore::Result resultOf(const QKeychain::Job *job)
{
    SecretStore::Result result;
    switch (job->error()) {
    case QKeychain::NoError:
        result.status = SecretStore::Status::Ok;
        break;
    case QKeychain::EntryNotFound:
        result.status = SecretStore::Status::NotFound;
        break;
    default:
        result.status = SecretStore::Status::Unavailable;
        result.detail = job->errorString();
        break;
    }
    return result;
}

} // namespace

KeychainStore::KeychainStore(QString service) : m_service(std::move(service)) {}

void KeychainStore::read(const QString &key, Done done)
{
    auto *job = new QKeychain::ReadPasswordJob(m_service);
    run(job, key, [done = std::move(done)](QKeychain::Job *finished) {
        Result result = resultOf(finished);
        if (result.status == Status::Ok)
            result.value = static_cast<QKeychain::ReadPasswordJob *>(finished)->textData();
        if (done)
            done(result);
    });
}

void KeychainStore::write(const QString &key, const QString &value, Done done)
{
    auto *job = new QKeychain::WritePasswordJob(m_service);
    job->setTextData(value);
    run(job, key, [done = std::move(done)](QKeychain::Job *finished) {
        if (done)
            done(resultOf(finished));
    });
}

void KeychainStore::remove(const QString &key, Done done)
{
    auto *job = new QKeychain::DeletePasswordJob(m_service);
    run(job, key, [done = std::move(done)](QKeychain::Job *finished) {
        if (done)
            done(resultOf(finished));
    });
}

} // namespace mirantepages
