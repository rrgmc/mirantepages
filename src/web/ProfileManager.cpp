// Adapted from mirante-core src/web/ProfileManager.cpp.
#include "web/ProfileManager.h"

#include "web/EngineIdentity.h"
#include "web/WebPage.h"

#include "core/WorkspaceKey.h"

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QWebEngineCookieStore>
#include <QWebEngineDownloadRequest>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <QtDebug>

#include <vector>

namespace mirantepages {

namespace {

const QString kDefaultProfile = QStringLiteral("default");

// How often, and how long apart, a locked profile folder is tried again.
constexpr int kRemoveAttempts = 40;
constexpr int kRemoveIntervalMs = 250;
// How long the destructor waits for cache clears still running.
constexpr int kClearWaitMs = 5000;

// Whether a profile id has a folder of its own. An id that is not a plain
// name maps to the default's folder, which is not its own to remove or
// clear.
bool ownsFolder(const QString &profileId)
{
    return isPlainName(profileId);
}

// The folder name under root for a workspace id. An id from synced data
// that could reach outside root is hashed.
QString workspaceFolder(const QString &id) { return workspaceKey(id); }


// Asks with a save dialog on the window that shows the download's page.
// Without such a window, as in tests, it answers empty, which cancels the
// download instead of blocking.
QString askWithDialog(QWebEngineDownloadRequest *download, const QString &suggested)
{
    QWidget *window = nullptr;
    if (qobject_cast<QApplication *>(QCoreApplication::instance()) && download->page()) {
        if (QWebEngineView *view = QWebEngineView::forPage(download->page()))
            window = view->window();
    }
    if (!window)
        return {};
    return QFileDialog::getSaveFileName(window, ProfileManager::tr("Save Download"), suggested);
}

// Removes a folder, trying again for a while if a file in it is still in use.
// done gets whether the folder is gone. The timer stops when the manager is
// destroyed.
void removeFolderSoon(QObject *owner, const QString &path, int attemptsLeft, std::function<void(bool)> done)
{
    QDir dir(path);
    const bool removed = !dir.exists() || dir.removeRecursively();
    if (removed || attemptsLeft <= 1) {
        if (!removed)
            qWarning().noquote() << "Could not remove the profile folder" << QDir::toNativeSeparators(path);
        if (done)
            done(removed);
        return;
    }
    QTimer::singleShot(kRemoveIntervalMs, owner, [owner, path, attemptsLeft, next = std::move(done)]() mutable {
        removeFolderSoon(owner, path, attemptsLeft - 1, std::move(next));
    });
}

} // namespace

struct ProfileManager::Private {
    ProfileManager *q = nullptr;
    QString root;
    // The open workspace's folder under root, from setWorkspace().
    QString workspace;
    // Loaded profiles by their folder. The manager deletes them.
    QHash<QString, QWebEngineProfile *> profiles;
    // Removed profiles, waiting for their cache to be cleared and for their
    // last page to go, then for deleteLater. Their folders are removed once
    // they are gone.
    std::vector<QPointer<QWebEngineProfile>> released;
    // Released profiles whose HTTP cache is still being cleared. Deleting a
    // profile while that runs corrupts memory, so they are deleted only
    // after clearHttpCacheCompleted.
    QSet<QWebEngineProfile *> clearing;
    // Folders being removed, and still to remove when the manager is
    // destroyed. profile() does not make a profile over one of them.
    QStringList pendingFolders;
    // Folders of profiles being cleared, and the temporary profile that
    // stands in for them meanwhile.
    QSet<QString> clearingFolders;
    QWebEngineProfile *standIn = nullptr;
    // The test's answer to where a download goes; empty for the dialog.
    std::function<QString(const QString &)> ask;
    // Settings' "Ask where to save each file".
    bool askWhereToSave = false;
    QString folder;   // from setDownloadFolder(); empty for the system's
    // Paths given to downloads that still run, so two downloads of one
    // name started together get two names before either file exists.
    QSet<QString> reserved;

    // Sets what every profile of the manager shares.
    void setUp(QWebEngineProfile *profile)
    {
        const QString engineAgent = profile->httpUserAgent();
        setEngineIdentity(profile, engineAgent, cleanUserAgent(engineAgent));
        profile->setDownloadPath(systemDownloadFolder());
        // Chromium's PDF viewer is a plugin, so a PDF is shown in its tab
        // only when plugins are on; otherwise it becomes a download.
        profile->settings()->setAttribute(QWebEngineSettings::PluginsEnabled, true);
        profile->settings()->setAttribute(QWebEngineSettings::PdfViewerEnabled, true);
        QObject::connect(profile, &QWebEngineProfile::downloadRequested, q,
                         [this](QWebEngineDownloadRequest *download) { handleDownload(download); });
    }

    void handleDownload(QWebEngineDownloadRequest *download)
    {
        if (askWhereToSave) {
            askWhere(download);
            return;
        }
        // As Chrome: straight to the download folder, under a free name.
        const QString target = q->downloadFolder();
        QDir().mkpath(target);
        const QString path = uniqueDownloadPath(target, download->downloadFileName(), [this](const QString &candidate) {
            return reserved.contains(candidate) || QFileInfo::exists(candidate);
        });
        accept(download, path);
    }

    void accept(QWebEngineDownloadRequest *download, const QString &path)
    {
        const QFileInfo info(path);
        download->setDownloadDirectory(info.absolutePath());
        download->setDownloadFileName(info.fileName());
        reserved.insert(info.absoluteFilePath());
        QObject::connect(download, &QWebEngineDownloadRequest::isFinishedChanged, q,
                         [this, download, reservedPath = info.absoluteFilePath()] {
                             if (download->isFinished())
                                 reserved.remove(reservedPath);
                         });
        QObject::connect(download, &QObject::destroyed, q,
                         [this, reservedPath = info.absoluteFilePath()] { reserved.remove(reservedPath); });
        download->accept();
        emit q->downloadAccepted(download);
    }

    void askWhere(QWebEngineDownloadRequest *download)
    {
        const QString suggested = QDir(q->downloadFolder()).filePath(download->downloadFileName());
        const QString path = ask ? ask(suggested) : askWithDialog(download, suggested);
        // A dialog runs its own event loop, so the request may have been
        // cancelled meanwhile.
        if (download->state() != QWebEngineDownloadRequest::DownloadRequested)
            return;
        if (path.isEmpty()) {
            download->cancel();
            return;
        }
        accept(download, path);
    }

    // The profile kept in path, made on first use. Its Qt storage name must
    // be unique in the process, so it names the workspace too.
    QWebEngineProfile *profileAt(const QString &path, const QString &qtName)
    {
        if (QWebEngineProfile *existing = profiles.value(path))
            return existing;

        QDir().mkpath(path);
        auto *profile = new QWebEngineProfile(qtName, q);
        // A named profile makes an empty folder under the default data path
        // before it can be moved. Qt has no way to name it without that. The
        // folder stays: Chromium keeps using that path for some storage, and
        // on Windows it stops the app if the folder is gone.
        profile->setPersistentStoragePath(path);
        profile->setCachePath(QDir(path).filePath(QStringLiteral("cache")));
        profile->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);
        profile->setPersistentPermissionsPolicy(QWebEngineProfile::PersistentPermissionsPolicy::StoreOnDisk);
        setUp(profile);
        profiles.insert(path, profile);
        return profile;
    }

    // Removes the profile kept in this folder, loaded or not, and the
    // folder. done runs once the folder is gone, with true, or once the
    // attempts ran out, with false.
    void removeFolder(const QString &path, std::function<void(bool)> done = {})
    {
        if (pendingFolders.contains(path))
            return;
        pendingFolders.append(path);
        // Once the folder is gone, it can be removed again later, such as a
        // profile cleared twice.
        auto finished = [this, path, then = std::move(done)](bool removed) {
            pendingFolders.removeAll(path);
            if (then)
                then(removed);
        };

        QWebEngineProfile *profile = profiles.take(path);
        if (!profile) {
            removeFolderSoon(q, path, kRemoveAttempts, std::move(finished));
            return;
        }
        // A loaded profile: clear what can be cleared now, then release it.
        // Its folder is removed once the profile is gone.
        QObject::connect(profile, &QObject::destroyed, q, [this, path, whenGone = std::move(finished)] {
            removeFolderSoon(q, path, kRemoveAttempts, whenGone);
        });
        released.emplace_back(profile);
        // The profile is deleted only once its cache is cleared, see
        // clearing, and once no page uses it. Pages that no view closed,
        // such as a sign-in dialog's, keep it until they go.
        clearing.insert(profile);
        QObject::connect(
            profile, &QWebEngineProfile::clearHttpCacheCompleted, q,
            [this, profile] {
                clearing.remove(profile);
                whenUnused(profile, q, [profile] { profile->deleteLater(); });
            },
            Qt::SingleShotConnection);
        profile->cookieStore()->deleteAllCookies();
        profile->clearHttpCache();
    }
};

ProfileManager::ProfileManager(const QString &root, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->root = root;
}

ProfileManager::~ProfileManager()
{
    // The profiles are deleted here, before the manager returns, and not
    // later with its other QObject children.
    for (QWebEngineProfile *profile : std::as_const(d->profiles))
        delete profile;
    d->profiles.clear();
    delete d->standIn;
    d->standIn = nullptr;
    // Released profiles still clearing their cache cannot be deleted safely
    // yet, so wait a little for the clears to end.
    if (!d->clearing.isEmpty()) {
        QEventLoop loop;
        QTimer::singleShot(kClearWaitMs, &loop, &QEventLoop::quit);
        for (QWebEngineProfile *profile : std::as_const(d->clearing))
            connect(profile, &QWebEngineProfile::clearHttpCacheCompleted, &loop, [this, &loop] {
                if (d->clearing.isEmpty())
                    loop.quit();
            });
        if (!d->clearing.isEmpty())
            loop.exec();
    }
    for (const QPointer<QWebEngineProfile> &profile : d->released) {
        if (profile) {
            disconnect(profile.data(), nullptr, this, nullptr);
            delete profile.data();
        }
    }
    d->released.clear();
    // One last try for folders of removed profiles. Ones still locked stay.
    for (const QString &path : std::as_const(d->pendingFolders))
        QDir(path).removeRecursively();
}

QString ProfileManager::storageName(const QString &profileId)
{
    // Ids come from synced data, so one that is not a plain name, and could
    // reach outside the profiles folder, uses the default's instead.
    const QString id = isPlainName(profileId) ? profileId : kDefaultProfile;
    return QStringLiteral("p-%1").arg(id);
}

void ProfileManager::setWorkspace(const QString &workspaceId)
{
    d->workspace = workspaceFolder(workspaceId);
}

QString ProfileManager::workspace() const { return d->workspace; }

QString ProfileManager::storagePath(const QString &profileId) const
{
    const QDir root(d->root);
    const QString name = storageName(profileId.isEmpty() ? kDefaultProfile : profileId);
    return d->workspace.isEmpty() ? root.filePath(name) : QDir(root.filePath(d->workspace)).filePath(name);
}

QWebEngineProfile *ProfileManager::profile(const QString &profileId)
{
    const QString name = storageName(profileId.isEmpty() ? kDefaultProfile : profileId);
    const QString path = storagePath(profileId);
    // A profile being cleared or removed must not be made again over its
    // folder. A profile without a storage name is off the record: it keeps
    // nothing.
    if (d->clearingFolders.contains(path) || d->pendingFolders.contains(path)) {
        if (!d->standIn) {
            d->standIn = new QWebEngineProfile(this);
            d->setUp(d->standIn);
        }
        return d->standIn;
    }
    const QString qtName = d->workspace.isEmpty() ? name : d->workspace + QLatin1Char('_') + name;
    return d->profileAt(path, qtName);
}

void ProfileManager::removeProfile(const QString &profileId)
{
    if (profileId.isEmpty() || !ownsFolder(profileId))
        return;
    // The views close the pages that no item holds before anything goes.
    emit profileRemoved(profileId);
    d->removeFolder(storagePath(profileId));
}

void ProfileManager::clearProfile(const QString &profileId)
{
    const QString id = profileId.isEmpty() ? kDefaultProfile : profileId;
    if (!ownsFolder(id))
        return;
    const QString path = storagePath(id);
    if (d->clearingFolders.contains(path))
        return;
    d->clearingFolders.insert(path);
    emit profileClearing(id);
    // The views delete their pages later, and the profile must go after them.
    QTimer::singleShot(0, this, [this, id, path] {
        // A folder that could not be removed still ends the clearing, so
        // the views can load their pages again. removeFolderSoon() warned.
        d->removeFolder(path, [this, id, path](bool) {
            d->clearingFolders.remove(path);
            emit profileCleared(id);
        });
    });
}

bool ProfileManager::isClearing(const QString &profileId) const
{
    return d->clearingFolders.contains(storagePath(profileId));
}

void ProfileManager::setAskWhereToSave(bool ask) { d->askWhereToSave = ask; }

bool ProfileManager::asksWhereToSave() const { return d->askWhereToSave; }

void ProfileManager::setDownloadFolder(const QString &folder) { d->folder = folder; }

QString ProfileManager::downloadFolder() const
{
    if (!d->folder.isEmpty() && QDir().mkpath(d->folder) && QFileInfo(d->folder).isWritable())
        return d->folder;
    if (!d->folder.isEmpty())
        qWarning().noquote() << "Cannot save downloads in" << QDir::toNativeSeparators(d->folder)
                             << "; using the system's download folder";
    return systemDownloadFolder();
}

void ProfileManager::setDownloadPath(std::function<QString(const QString &)> ask)
{
    d->ask = std::move(ask);
}

QString systemDownloadFolder()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return folder.isEmpty() ? QDir::homePath() : folder;
}

QString uniqueDownloadPath(const QString &folder, const QString &fileName,
                           const std::function<bool(const QString &)> &taken)
{
    const QDir dir(folder);
    const QString name = fileName.isEmpty() ? QStringLiteral("download") : fileName;
    const QString first = dir.filePath(name);
    if (!taken(first))
        return first;
    // The extension, kept after the number: the last one, or a double one
    // such as ".tar.gz". A name that starts with its only dot has none.
    static const QRegularExpression doubleSuffix(QStringLiteral("\\.tar\\.[^.]+$"),
                                                 QRegularExpression::CaseInsensitiveOption);
    qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    if (const QRegularExpressionMatch match = doubleSuffix.match(name); match.hasMatch())
        dot = match.capturedStart();
    if (dot <= 0)
        dot = name.size();
    const QString stem = name.left(dot);
    const QString suffix = name.mid(dot);
    for (int n = 1;; ++n) {
        const QString candidate = dir.filePath(stem + QStringLiteral(" (") + QString::number(n) + QLatin1Char(')') + suffix);
        if (!taken(candidate))
            return candidate;
    }
}

QString cleanUserAgent(const QString &userAgent)
{
    // Some identity providers refuse a browser that names itself embedded.
    static const QRegularExpression token(QStringLiteral("\\s*QtWebEngine/\\S+"));
    return QString(userAgent).remove(token).simplified();
}

} // namespace mirantepages
