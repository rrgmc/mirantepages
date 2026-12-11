#include "web/PluginNetwork.h"

namespace mirantepages {

// Skeleton: part A of docs/plans/m8-plugins-network.md implements this.

struct PluginNetwork::Private {
    QString userAgent;
    plugins::FetchPolicy policy;
};

PluginNetwork::PluginNetwork(QString userAgent, QObject *parent)
    : PluginNetwork(std::move(userAgent), plugins::FetchPolicy{}, parent)
{
}

PluginNetwork::PluginNetwork(QString userAgent, plugins::FetchPolicy policy, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->userAgent = std::move(userAgent);
    d->policy = std::move(policy);
}

PluginNetwork::~PluginNetwork() = default;

const plugins::FetchPolicy &PluginNetwork::policy() const { return d->policy; }

void PluginNetwork::fetch(const QString &pluginId, const QStringList &hosts, plugins::FetchRequest request,
                          QObject *owner, std::function<void(const FetchAnswer &)> done)
{
    (void)pluginId;
    (void)hosts;
    (void)request;
    (void)owner;
    (void)done;
}

void PluginNetwork::cancel(QObject *owner) { (void)owner; }

int PluginNetwork::runningCount(const QString &pluginId) const
{
    (void)pluginId;
    return 0;
}

int PluginNetwork::waitingCount(const QString &pluginId) const
{
    (void)pluginId;
    return 0;
}

} // namespace mirantepages
