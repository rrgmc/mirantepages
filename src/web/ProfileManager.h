// Adapted from mirante-core src/web/ProfileManager.h.
#pragma once

#include <QObject>
#include <QString>

#include <functional>
#include <memory>

class QWebEngineProfile;

namespace mirantepages {

// Creates and owns the QWebEngineProfiles that keep web logins: one for each
// profile of the open workspace, by its id, made on first use. Each
// workspace keeps its own, in root/<workspace id>/p-<profile id>. See
// docs/web-views.md#profiles and decision 0008.
//
// Every profile is persistent (ForcePersistentCookies), has Chromium's user
// agent without its QtWebEngine part, and asks where to save a download,
// starting in the system's download folder. A profile may report a newer
// Chrome version (setChromeVersion()).
//
// A profile must outlive every page that uses it, so the manager is destroyed
// after all web views. A profile that the manager releases, after
// removeProfile() or clearProfile(), is deleted only once no WebPage uses it
// (see pagesUsing() in WebPage.h). Plain QWebEnginePages are not counted.
class ProfileManager : public QObject {
    Q_OBJECT
public:
    // root is the folder that holds every workspace's profiles. main.cpp
    // passes the web data folder: <app local data>/profiles, or --web-data.
    explicit ProfileManager(const QString &root, QObject *parent = nullptr);
    ~ProfileManager() override;

    // "p-<id>". An id that is not made of letters, digits, "-" and "_"
    // gives the name of the id "default".
    static QString storageName(const QString &profileId);

    // Chooses the workspace whose profiles profile() gives, by its id. The
    // main window calls it when a workspace opens, before any view asks for
    // a profile. An id that is not a plain name is hashed. Profiles of the
    // workspace before stay loaded until the manager goes, since pages of
    // it may still close.
    void setWorkspace(const QString &workspaceId);
    QString workspace() const;   // the folder name under root; empty before setWorkspace()
    // root/<workspace>/<storageName(profileId)>.
    QString storagePath(const QString &profileId) const;

    // The profile with this id, made when first asked for. An empty id
    // means "default". The manager does not check that the workspace lists
    // the id; profiles::ofItem() does that. While the profile's folder is
    // being cleared or removed, it gives a temporary profile that keeps
    // nothing, shared by all such ids; once the folder is gone, a new empty
    // profile.
    QWebEngineProfile *profile(const QString &profileId);

    // Removes a profile's logins on this computer, after the user deleted
    // the profile. profileRemoved() comes first, before anything is
    // released, so views close the pages that no item holds, such as
    // temporary tabs and Inbox previews. Then it clears the profile's
    // cookies and cache, deletes the profile once no page uses it, and then
    // removes its folder. An empty id, or one that is not a plain name and
    // so maps to the default's folder, does nothing.
    void removeProfile(const QString &profileId);
    // Deletes a profile's logins, cookies, cache and site data on this
    // computer, and keeps the profile. profileClearing() comes first, so
    // views drop their pages, and profileCleared() at the end, so they can
    // load them again; it comes also when the folder could not be removed.
    // While it runs, profile() gives a temporary profile that keeps nothing.
    // An empty id means "default". An id that is not a plain name does
    // nothing.
    void clearProfile(const QString &profileId);

    // Makes the profile with this id, in the current workspace, report this
    // Chrome major version in its user agent and client hints, now if it is
    // loaded and else when it is made. A version that is not newer than the
    // engine's, such as 0, reports the engine's own. Loaded pages take it
    // on their next load. The main window sets it from each profile's
    // chromeVersion. See docs/web-views.md#reported-chrome-version.
    void setChromeVersion(const QString &profileId, int major);
    // The version set for the profile, or 0.
    int chromeVersion(const QString &profileId) const;
    bool isClearing(const QString &profileId) const;

    // Asks where to save a download, given the suggested full path in the
    // download folder. Empty cancels it. The default shows a save dialog;
    // tests answer instead.
    void setDownloadPath(std::function<QString(const QString &suggested)> ask);

signals:
    void profileClearing(const QString &profileId);
    void profileCleared(const QString &profileId);
    void profileRemoved(const QString &profileId);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

// Chromium's user agent without the "QtWebEngine/<version>" part, so sites
// see an ordinary Chromium. Pure, for tests.
QString cleanUserAgent(const QString &userAgent);

} // namespace mirantepages
