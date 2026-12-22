#include "web/PluginSecrets.h"

#include "core/DeviceSettings.h"
#include "core/WorkspaceKey.h"
#include "web/SecretStore.h"

#include <QDebug>
#include <QList>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>

#include <memory>
#include <utility>

namespace mirantepages {

namespace {

const QString kUnavailable = QStringLiteral("unavailable");
const QString kBadRequest = QStringLiteral("badRequest");
const QString kTooLarge = QStringLiteral("tooLarge");

bool isValidName(const QString &name)
{
    // anchoredPattern, not ^…$: "$" also matches before a final newline.
    static const QRegularExpression valid(QRegularExpression::anchoredPattern(QStringLiteral("[A-Za-z0-9_.-]{1,64}")));
    return valid.match(name).hasMatch();
}

// Names are not case-sensitive on any system, because Windows' Credential
// Manager compares target names without case while the index and the other
// key stores do not. A checked name is ASCII, so toLower is exact; the index
// and the store key hold only this form.
QString normalName(const QString &name) { return name.toLower(); }

SecretAnswer error(const QString &code, const QString &message)
{
    SecretAnswer answer;
    answer.code = code;
    answer.message = message;
    return answer;
}

// The store's detail goes to the log only: it may name accounts or paths,
// which are not the page's to see.
void warnUnavailable(const QString &detail)
{
    qWarning().noquote() << "The key store cannot be used for plugin secrets:" << detail;
}

// A caller's callback, dropped once its owner is gone. A null owner never
// drops it.
template<typename Answer>
class Reply {
public:
    Reply(QObject *owner, std::function<void(const Answer &)> done)
        : m_owner(owner), m_owned(owner != nullptr), m_done(std::move(done))
    {
    }

    void operator()(const Answer &answer) const
    {
        if ((m_owned && !m_owner) || !m_done)
            return;
        m_done(answer);
    }

private:
    QPointer<QObject> m_owner;
    bool m_owned;
    std::function<void(const Answer &)> m_done;
};

} // namespace

// One queue of jobs for every plugin and workspace. A job makes its store
// calls one after another and calls finish once, after its last answer; only
// then does the next job start. So the names index and the store change in
// the order the calls came, and a set never races a remove of the same name.
struct PluginSecrets::Private {
    using Finish = std::function<void()>;
    using Job = std::function<void(Finish finish)>;

    Private(SecretStore &s, DeviceSettings &ds) : store(s), settings(ds) {}

    SecretStore &store;
    DeviceSettings &settings;
    PluginSecrets *q = nullptr;
    QString workspace;
    QList<Job> waiting;
    bool running = false;
    bool startPosted = false;
    // Store answers may come after this object is gone; they hold a weak
    // reference to this and do nothing once it has expired.
    std::shared_ptr<int> alive = std::make_shared<int>(0);

    void enqueue(Job job);
    void startNext();
    QString key(const QString &wsKey, const QString &pluginId, const QString &name);
    // Removes name from the index of a plugin in a workspace, and says
    // whether it was there.
    bool unindex(const QString &wsKey, const QString &pluginId, const QString &name);
    // Answers on a later turn of the event loop: for checks that refuse
    // before any job, so no callback runs before the call returns.
    template<typename Answer>
    void answerLater(const Reply<Answer> &reply, const Answer &answer);
    // The checks every call makes first; an empty code when all pass.
    SecretAnswer check(const QString &workspaceId, const QString &name) const;
};

void PluginSecrets::Private::enqueue(Job job)
{
    waiting.append(std::move(job));
    // The first job starts on a later turn too, so even its own refusals,
    // such as a 33rd name, come after the call returned.
    if (running || startPosted)
        return;
    startPosted = true;
    QTimer::singleShot(0, q, [this] {
        startPosted = false;
        startNext();
    });
}

void PluginSecrets::Private::startNext()
{
    if (running || waiting.isEmpty())
        return;
    running = true;
    const Job job = waiting.takeFirst();
    const std::weak_ptr<int> weak = alive;
    // finish may run after this object is gone, from a store answer that
    // checked first but whose reply destroyed it.
    job([this, weak] {
        if (weak.expired())
            return;
        running = false;
        startNext();
    });
}

QString PluginSecrets::Private::key(const QString &wsKey, const QString &pluginId, const QString &name)
{
    return settings.pluginSecretsId() + QLatin1Char('/') + wsKey + QLatin1Char('/') + pluginId + QLatin1Char('/')
           + name;
}

bool PluginSecrets::Private::unindex(const QString &wsKey, const QString &pluginId, const QString &name)
{
    QStringList names = settings.pluginSecretNames(wsKey, pluginId);
    if (names.removeAll(name) == 0)
        return false;
    settings.setPluginSecretNames(wsKey, pluginId, names);
    return true;
}

template<typename Answer>
void PluginSecrets::Private::answerLater(const Reply<Answer> &reply, const Answer &answer)
{
    QTimer::singleShot(0, q, [reply, answer] { reply(answer); });
}

SecretAnswer PluginSecrets::Private::check(const QString &workspaceId, const QString &name) const
{
    if (workspaceId.isEmpty())
        return error(kUnavailable, PluginSecrets::tr("No workspace is open."));
    if (!isValidName(name))
        return error(kBadRequest, PluginSecrets::tr("A secret's name must have 1 to 64 letters, digits, "
                                                    "\"_\", \".\" or \"-\"."));
    return {};
}

namespace {

SecretAnswer unavailable()
{
    return error(kUnavailable, PluginSecrets::tr("The system's key store cannot be used here."));
}

} // namespace

PluginSecrets::PluginSecrets(SecretStore &store, DeviceSettings &settings, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(store, settings))
{
    d->q = this;
}

PluginSecrets::~PluginSecrets() = default;

void PluginSecrets::setWorkspace(const QString &workspaceId) { d->workspace = workspaceId; }

QString PluginSecrets::workspace() const { return d->workspace; }

void PluginSecrets::get(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
                        std::function<void(const SecretAnswer &)> done)
{
    const Reply<SecretAnswer> reply(owner, std::move(done));
    if (const SecretAnswer refused = d->check(workspaceId, name); !refused.code.isEmpty()) {
        d->answerLater(reply, refused);
        return;
    }
    const QString wsKey = workspaceKey(workspaceId);
    d->enqueue([this, wsKey, pluginId, name = normalName(name), reply](Private::Finish finish) {
        const std::weak_ptr<int> weak = d->alive;
        d->store.read(d->key(wsKey, pluginId, name), [weak, reply, finish](const SecretStore::Result &result) {
            if (weak.expired())
                return;
            SecretAnswer answer;
            switch (result.status) {
            case SecretStore::Status::Ok:
                answer.value = result.value;
                break;
            case SecretStore::Status::NotFound:
                break;
            case SecretStore::Status::Unavailable:
                warnUnavailable(result.detail);
                answer = unavailable();
                break;
            }
            reply(answer);
            finish();
        });
    });
}

void PluginSecrets::set(const QString &workspaceId, const QString &pluginId, const QString &name,
                        const QString &value, QObject *owner, std::function<void(const SecretAnswer &)> done)
{
    const Reply<SecretAnswer> reply(owner, std::move(done));
    SecretAnswer refused = d->check(workspaceId, name);
    if (refused.code.isEmpty() && value.toUtf8().size() > kMaxValueBytes)
        refused = error(kTooLarge,
                        tr("A secret's value must be at most %1 bytes in UTF-8.").arg(kMaxValueBytes));
    if (!refused.code.isEmpty()) {
        d->answerLater(reply, refused);
        return;
    }
    const QString wsKey = workspaceKey(workspaceId);
    d->enqueue([this, wsKey, pluginId, name = normalName(name), value, reply](Private::Finish finish) {
        // The count is checked when the job runs, after the jobs before it
        // have added their names.
        QStringList names = d->settings.pluginSecretNames(wsKey, pluginId);
        const bool added = !names.contains(name);
        if (added && names.size() >= kMaxNames) {
            reply(error(kTooLarge, tr("A plugin can keep at most %1 secrets in a workspace.").arg(kMaxNames)));
            finish();
            return;
        }
        // The name goes in the index before the value goes in the store, so
        // a value is never kept that Forget Secrets cannot find.
        if (added) {
            names.append(name);
            d->settings.setPluginSecretNames(wsKey, pluginId, names);
            emit changed();
        }
        const std::weak_ptr<int> weak = d->alive;
        d->store.write(d->key(wsKey, pluginId, name), value,
                       [this, weak, wsKey, pluginId, name, added, reply, finish](const SecretStore::Result &result) {
                           if (weak.expired())
                               return;
                           if (result.status == SecretStore::Status::Ok) {
                               reply({});
                           } else {
                               warnUnavailable(result.detail);
                               if (added && d->unindex(wsKey, pluginId, name))
                                   emit changed();
                               reply(unavailable());
                           }
                           finish();
                       });
    });
}

void PluginSecrets::remove(const QString &workspaceId, const QString &pluginId, const QString &name,
                           QObject *owner, std::function<void(const SecretAnswer &)> done)
{
    const Reply<SecretAnswer> reply(owner, std::move(done));
    if (const SecretAnswer refused = d->check(workspaceId, name); !refused.code.isEmpty()) {
        d->answerLater(reply, refused);
        return;
    }
    const QString wsKey = workspaceKey(workspaceId);
    d->enqueue([this, wsKey, pluginId, name = normalName(name), reply](Private::Finish finish) {
        const std::weak_ptr<int> weak = d->alive;
        // The value leaves the store before its name leaves the index; a
        // value that was not there counts as removed.
        d->store.remove(d->key(wsKey, pluginId, name),
                        [this, weak, wsKey, pluginId, name, reply, finish](const SecretStore::Result &result) {
                            if (weak.expired())
                                return;
                            if (result.status == SecretStore::Status::Unavailable) {
                                warnUnavailable(result.detail);
                                reply(unavailable());
                            } else {
                                if (d->unindex(wsKey, pluginId, name))
                                    emit changed();
                                reply({});
                            }
                            finish();
                        });
    });
}

bool PluginSecrets::hasSecrets(const QString &pluginId) const
{
    return !d->settings.pluginSecretWorkspaces(pluginId).isEmpty();
}

QStringList PluginSecrets::pluginsWithSecrets() const
{
    QStringList ids = d->settings.pluginsWithSecretNames();
    ids.removeAll(accountsOwner());
    return ids;
}

void PluginSecrets::forget(const QString &pluginId, QObject *owner, std::function<void(const QString &error)> done)
{
    const Reply<QString> reply(owner, std::move(done));
    d->enqueue([this, pluginId, reply](Private::Finish finish) {
        // Every name of the plugin in every workspace, as the index has
        // them when the job starts.
        auto left = std::make_shared<QList<std::pair<QString, QString>>>();
        const QStringList workspaces = d->settings.pluginSecretWorkspaces(pluginId);
        for (const QString &wsKey : workspaces) {
            const QStringList names = d->settings.pluginSecretNames(wsKey, pluginId);
            for (const QString &name : names)
                left->append({wsKey, name});
        }
        const std::weak_ptr<int> weak = d->alive;
        // Removes the first name left, then calls itself for the next. It
        // holds itself only through the store's callback, so it is freed
        // when the last answer has run.
        auto step = std::make_shared<std::function<void()>>();
        *step = [this, weak, pluginId, reply, finish, left, wstep = std::weak_ptr(step)] {
            if (left->isEmpty()) {
                reply(QString());
                finish();
                return;
            }
            const std::pair<QString, QString> first = left->takeFirst();
            const QString wsKey = first.first;
            const QString name = first.second;
            d->store.remove(d->key(wsKey, pluginId, name), [this, weak, pluginId, reply, finish, wsKey, name,
                                                            next = wstep.lock()](const SecretStore::Result &result) {
                if (weak.expired())
                    return;
                if (result.status == SecretStore::Status::Unavailable) {
                    warnUnavailable(result.detail);
                    reply(tr("The system's key store cannot be used now. Nothing more was forgotten."));
                    finish();
                    return;
                }
                if (d->unindex(wsKey, pluginId, name))
                    emit changed();
                if (!weak.expired())
                    (*next)();
            });
        };
        (*step)();
    });
}

} // namespace mirantepages
