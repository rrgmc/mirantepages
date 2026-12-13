// Adapted from mirante-core src/web/ProfileManager.h.
#pragma once

#include <QObject>
#include <QString>

#include <functional>
#include <memory>

class QWebEngineDownloadRequest;
class QWebEngineProfile;

namespace mirantepages {

// Creates and owns the QWebEngineProfiles that keep web logins: one for each
// profile of the open workspace, by its id, made on first use. Each
// workspace keeps its own, in root/<workspace id>/p-<profile id>. See
// docs/web-views.md#profiles and decision 0008.
//
// Every profile is persistent (ForcePersistentCookies), has Chromium's user
// agent without its QtWebEngine part, and saves a download straight to the
// system's download folder, under a name no file has, as Chrome does; with
// setAskWhereToSave(true) it asks where instead. See decision 0093.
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
    bool isClearing(const QString &profileId) const;

    // Whether a download asks where to save it, Settings' "Ask where to save
    // each file". Off, the default, it goes straight to the download folder.
    void setAskWhereToSave(bool ask);
    bool asksWhereToSave() const;
    // The folder downloads go to, from Settings; empty, the default, is
    // systemDownloadFolder(). downloadFolder() makes a chosen folder that
    // is missing, and gives the system's when it cannot, as when its disk
    // is not there. Tests give a temporary one.
    void setDownloadFolder(const QString &folder);
    QString downloadFolder() const;
    // Asks where to save a download, given the suggested full path in the
    // download folder. Empty cancels it. The default shows a save dialog;
    // tests answer instead. Used only while setAskWhereToSave(true).
    void setDownloadPath(std::function<QString(const QString &suggested)> ask);

signals:
    void profileClearing(const QString &profileId);
    void profileCleared(const QString &profileId);
    void profileRemoved(const QString &profileId);
    // A download of any profile, after the user chose where to save it.
    // main.cpp hands it to the DownloadList.
    void downloadAccepted(QWebEngineDownloadRequest *download);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

// The system's download folder, else the home folder.
QString systemDownloadFolder();

// Where a download named fileName goes in folder: fileName, or, when taken()
// says that path is in use, "name (1).ext", "name (2).ext" and on, as Chrome
// names them. A double extension such as ".tar.gz" stays whole. An empty
// name is "download". Pure, for tests.
QString uniqueDownloadPath(const QString &folder, const QString &fileName,
                           const std::function<bool(const QString &path)> &taken);

// Chromium's user agent without the "QtWebEngine/<version>" part, so sites
// see an ordinary Chromium. Pure, for tests.
QString cleanUserAgent(const QString &userAgent);

} // namespace mirantepages
