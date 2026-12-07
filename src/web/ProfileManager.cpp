// Adapted from mirante-core src/web/ProfileManager.cpp.
#include "web/ProfileManager.h"

#include <QWebEngineProfile>

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct ProfileManager::Private {
    QString root;
    QString workspace;
};

ProfileManager::ProfileManager(const QString &root, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->root = root;
}

ProfileManager::~ProfileManager() = default;

QString ProfileManager::storageName(const QString &profileId) { return QStringLiteral("p-") + profileId; }

void ProfileManager::setWorkspace(const QString &workspaceId) { d->workspace = workspaceId; }

QString ProfileManager::workspace() const { return d->workspace; }

QString ProfileManager::storagePath(const QString &profileId) const
{
    return d->root + QLatin1Char('/') + d->workspace + QLatin1Char('/') + storageName(profileId);
}

QWebEngineProfile *ProfileManager::profile(const QString &) { return nullptr; }

void ProfileManager::removeProfile(const QString &) {}

void ProfileManager::clearProfile(const QString &) {}

bool ProfileManager::isClearing(const QString &) const { return false; }

void ProfileManager::setDownloadPath(std::function<QString(const QString &)>) {}

QString cleanUserAgent(const QString &userAgent) { return userAgent; }

} // namespace mirantepages
