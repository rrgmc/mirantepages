#pragma once

#include "plugins/PluginFetchRules.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <memory>
#include <utility>

namespace mirantepages {

// The result of one fetch: a status, or an API error code.
struct FetchAnswer {
    QString code, message;                              // empty code on success
    int status = 0;
    QUrl url;                                           // after redirects
    QList<std::pair<QByteArray, QByteArray>> headers;   // names in lower case, repeats joined with ", "
    QByteArray body;
};

// fetch for plugin pages: one QNetworkAccessManager without cookies or
// cache, a queue per plugin, redirects followed through PluginFetchRules.
// See docs/plans/m8-plugins-network.md#pluginnetwork.
class PluginNetwork : public QObject {
    Q_OBJECT
public:
    // userAgent: the one plugin pages send.
    explicit PluginNetwork(QString userAgent, QObject *parent = nullptr);
    // Tests only: requests may go where policy allows, besides https.
    PluginNetwork(QString userAgent, plugins::FetchPolicy policy, QObject *parent = nullptr);
    ~PluginNetwork() override;   // aborts every request; calls no callback

    const plugins::FetchPolicy &policy() const;

    // Queues request for pluginId; done is called once, later, unless owner
    // is destroyed or cancel(owner) is called first. hosts: the running
    // manifest's, for redirects.
    void fetch(const QString &pluginId, const QStringList &hosts, plugins::FetchRequest request, QObject *owner,
               std::function<void(const FetchAnswer &)> done);
    // Drops owner's waiting requests and aborts its running ones, without
    // calling their callbacks.
    void cancel(QObject *owner);

    int runningCount(const QString &pluginId) const;   // for tests
    int waitingCount(const QString &pluginId) const;   // for tests

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
