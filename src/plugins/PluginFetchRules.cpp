#include "plugins/PluginFetchRules.h"

namespace mirantepages::plugins {

// Skeleton: part A of docs/plans/m8-plugins-network.md implements these.

FetchCheck checkFetch(const QJsonObject &args, const QStringList &hosts, const FetchPolicy &policy)
{
    (void)args;
    (void)hosts;
    (void)policy;
    return {std::nullopt, QStringLiteral("unknownMethod"), QStringLiteral("Not implemented yet.")};
}

FetchCheck checkTarget(const QUrl &url, const QStringList &hosts, const FetchPolicy &policy)
{
    (void)url;
    (void)hosts;
    (void)policy;
    return {std::nullopt, QStringLiteral("hostNotAllowed"), QStringLiteral("Not implemented yet.")};
}

bool isFollowedRedirect(int status)
{
    (void)status;
    return false;
}

FetchCheck followRedirect(const FetchRequest &from, int status, const QUrl &location, const QStringList &hosts,
                          const FetchPolicy &policy)
{
    (void)from;
    (void)status;
    (void)location;
    (void)hosts;
    (void)policy;
    return {std::nullopt, QStringLiteral("hostNotAllowed"), QStringLiteral("Not implemented yet.")};
}

} // namespace mirantepages::plugins
