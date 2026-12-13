// Adapted from mirante-core tests/web/tst_profile_manager.cpp.
//
// Tests ProfileManager in a temporary folder: storage names and paths per
// workspace, one profile per id, persistent cookies, the user agent, cookie
// isolation between profiles, clearing and removing a profile, a removed
// profile kept until its last page goes, and downloads answered by the
// test. No test uses the network.
#include "web/ProfileManager.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QNetworkCookie>
#include <QPointer>
#include <QSet>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QWebEngineCookieStore>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>

#include <memory>

using namespace mirantepages;

namespace {

const QUrl kSite(QStringLiteral("https://example.com/"));
const QString kDefault = QStringLiteral("default");

// Opens a local page in a profile, so its cookie store is running, and
// records the names of the cookies that the store reports. Delete it before
// the profile.
class CookieNames : public QObject {
public:
    explicit CookieNames(QWebEngineProfile *profile)
        : m_store(profile->cookieStore()), m_page(new QWebEnginePage(profile, this))
    {
        connect(m_store, &QWebEngineCookieStore::cookieAdded, this,
                [this](const QNetworkCookie &cookie) { names.insert(QString::fromUtf8(cookie.name())); });
    }

    bool load()
    {
        QSignalSpy loaded(m_page, &QWebEnginePage::loadFinished);
        m_page->setUrl(QUrl(QStringLiteral("data:text/html,<p>page</p>")));
        return loaded.wait(10000);
    }

    void set(const QByteArray &name)
    {
        QNetworkCookie cookie(name, "1");
        cookie.setDomain(kSite.host());
        cookie.setPath(QStringLiteral("/"));
        m_store->setCookie(cookie, kSite);
        m_store->loadAllCookies();
    }

    bool waitFor(const QString &name)
    {
        return QTest::qWaitFor([&] { return names.contains(name); }, 10000);
    }

    QWebEnginePage *page() const { return m_page; }

    QSet<QString> names;

private:
    QWebEngineCookieStore *m_store;
    QWebEnginePage *m_page;
};

QString normalized(const QString &path)
{
    return QDir::cleanPath(QDir::fromNativeSeparators(path));
}

// Sets a cookie in a, and one in b, and returns the names that b's store
// reports once its own cookie arrived.
QSet<QString> cookiesSeenByOther(QWebEngineProfile *a, QWebEngineProfile *b)
{
    CookieNames inA(a);
    CookieNames inB(b);
    if (!inA.load() || !inB.load())
        return {QStringLiteral("page did not load")};

    inA.set("fromA");
    if (!inA.waitFor(QStringLiteral("fromA")))
        return {QStringLiteral("cookie never reached profile a")};

    inB.set("fromB");
    if (!inB.waitFor(QStringLiteral("fromB")))
        return {QStringLiteral("cookie never reached profile b")};
    // Give a stray cookie from a time to show up.
    QTest::qWait(300);
    return inB.names;
}

QString joined(const QSet<QString> &names)
{
    return QStringList(names.begin(), names.end()).join(u',');
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(content) == content.size();
}

} // namespace

class TestProfileManager : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> root;
    std::unique_ptr<ProfileManager> manager;

private slots:
    void initTestCase()
    {
        // Qt WebEngine keeps a folder for each named profile under the
        // application data folder. Test mode puts it with the test's files.
        QStandardPaths::setTestModeEnabled(true);
    }

    void init()
    {
        root = std::make_unique<QTemporaryDir>();
        QVERIFY(root->isValid());
        root->setAutoRemove(false);
        manager = std::make_unique<ProfileManager>(root->path());
        manager->setWorkspace(QStringLiteral("w1"));
    }

    void cleanup()
    {
        manager.reset();
        // Chromium closes some profile files a moment after the profile goes.
        const QString path = root->path();
        QVERIFY(QTest::qWaitFor([&] { return QDir(path).removeRecursively(); }, 15000));
        root.reset();
    }

    void userAgentWithoutQtWebEngine()
    {
        const QString agent = QStringLiteral(
            "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) "
            "QtWebEngine/6.10.3 Chrome/130.0.6723.192 Safari/537.36");
        QCOMPARE(cleanUserAgent(agent),
                 QStringLiteral("Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like "
                                "Gecko) Chrome/130.0.6723.192 Safari/537.36"));
        QCOMPARE(cleanUserAgent(QStringLiteral("Chrome/1 Safari/2")), QStringLiteral("Chrome/1 Safari/2"));
    }

    // Ids come from synced files, so one that could name another folder gives
    // the default's.
    void storageNames()
    {
        QCOMPARE(ProfileManager::storageName(QStringLiteral("work")), QStringLiteral("p-work"));
        QCOMPARE(ProfileManager::storageName(QStringLiteral("0b4c-9A_z")), QStringLiteral("p-0b4c-9A_z"));
        QCOMPARE(ProfileManager::storageName(QStringLiteral("../x")), QStringLiteral("p-default"));
        QCOMPARE(ProfileManager::storageName(QStringLiteral("a/b")), QStringLiteral("p-default"));
        QCOMPARE(manager->profile(QStringLiteral("..")), manager->profile(kDefault));
    }

    void profilesAndTheirSettings()
    {
        QWebEngineProfile *standard = manager->profile(kDefault);
        QWebEngineProfile *work = manager->profile(QStringLiteral("work-id"));
        QVERIFY(standard && work);

        QCOMPARE(standard->storageName(), QStringLiteral("w1_p-default"));
        QCOMPARE(work->storageName(), QStringLiteral("w1_p-work-id"));

        // Made once, then reused. An empty id means the default.
        QCOMPARE(manager->profile(kDefault), standard);
        QCOMPARE(manager->profile(QString()), standard);
        QCOMPARE(manager->profile(QStringLiteral("work-id")), work);
        QVERIFY(manager->profile(QStringLiteral("other")) != work);

        for (const QString &id : {kDefault, QStringLiteral("work-id")}) {
            QWebEngineProfile *profile = manager->profile(id);
            const QString path = manager->storagePath(id);
            QCOMPARE(normalized(path),
                     normalized(QDir(root->path()).filePath(QStringLiteral("w1/") + ProfileManager::storageName(id))));
            QCOMPARE(normalized(profile->persistentStoragePath()), normalized(path));
            QVERIFY(normalized(profile->cachePath()).startsWith(normalized(path) + QLatin1Char('/')));
            QVERIFY(QDir(path).exists());
            QVERIFY(!profile->isOffTheRecord());
            QCOMPARE(profile->persistentCookiesPolicy(), QWebEngineProfile::ForcePersistentCookies);
            QCOMPARE(profile->persistentPermissionsPolicy(),
                     QWebEngineProfile::PersistentPermissionsPolicy::StoreOnDisk);
            QVERIFY(!profile->httpUserAgent().contains(QLatin1String("QtWebEngine")));
            QVERIFY(profile->httpUserAgent().contains(QLatin1String("Chrome/")));
            QVERIFY(profile->settings()->testAttribute(QWebEngineSettings::PluginsEnabled));
            QVERIFY(profile->settings()->testAttribute(QWebEngineSettings::PdfViewerEnabled));
        }
    }

    // Each workspace keeps its profiles in a folder of its own, by its id, so
    // the same profile id in two workspaces gives two profiles.
    void workspacesKeepTheirOwn()
    {
        QCOMPARE(manager->workspace(), QStringLiteral("w1"));
        QWebEngineProfile *first = manager->profile(QStringLiteral("work"));
        QCOMPARE(normalized(first->persistentStoragePath()),
                 normalized(QDir(root->path()).filePath(QStringLiteral("w1/p-work"))));

        manager->setWorkspace(QStringLiteral("w2"));
        QWebEngineProfile *second = manager->profile(QStringLiteral("work"));
        QVERIFY(second != first);
        QCOMPARE(second->storageName(), QStringLiteral("w2_p-work"));
        QCOMPARE(normalized(manager->storagePath(QStringLiteral("work"))),
                 normalized(QDir(root->path()).filePath(QStringLiteral("w2/p-work"))));
        // Back to the first, its profile is the same one.
        manager->setWorkspace(QStringLiteral("w1"));
        QCOMPARE(manager->profile(QStringLiteral("work")), first);

        // An id that is not a plain name is hashed.
        manager->setWorkspace(QStringLiteral("C:/work/space"));
        QVERIFY(manager->workspace().startsWith(QStringLiteral("h-")));
        QCOMPARE(manager->workspace().size(), 18);
        manager->setWorkspace(QStringLiteral("../escape"));
        QVERIFY(manager->workspace().startsWith(QStringLiteral("h-")));
        QVERIFY(normalized(manager->storagePath(kDefault)).startsWith(normalized(root->path()) + QLatin1Char('/')));
    }

    void cookiesStayInTheirProfile()
    {
        const QSet<QString> seen =
            cookiesSeenByOther(manager->profile(QStringLiteral("a")), manager->profile(QStringLiteral("b")));
        QVERIFY2(seen.contains(QStringLiteral("fromB")), qPrintable(joined(seen)));
        QVERIFY2(!seen.contains(QStringLiteral("fromA")), qPrintable(joined(seen)));
    }

    void removeProfileRemovesItsFolder()
    {
        QWebEngineProfile *work = manager->profile(QStringLiteral("work"));
        manager->profile(QStringLiteral("workshop"));
        manager->profile(kDefault);

        // Write a cookie to disk in the loaded profile. The page goes before
        // the profile is removed, as the app's views go first.
        {
            CookieNames inWork(work);
            QVERIFY(inWork.load());
            inWork.set("session");
            QVERIFY(inWork.waitFor(QStringLiteral("session")));
        }

        // A profile that is not loaded loses its folder too.
        const QString unloaded = manager->storagePath(QStringLiteral("unloaded"));
        QVERIFY(QDir().mkpath(QDir(unloaded).filePath(QStringLiteral("cache"))));

        QPointer<QWebEngineProfile> released(work);
        manager->removeProfile(QStringLiteral("work"));
        manager->removeProfile(QStringLiteral("unloaded"));
        // An id that is not a plain name maps to the default's folder, which
        // is not its own to remove.
        manager->removeProfile(QStringLiteral("../x"));
        manager->removeProfile(QString());

        QTRY_VERIFY_WITH_TIMEOUT(released.isNull(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(manager->storagePath(QStringLiteral("work"))).exists(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(unloaded).exists(), 15000);

        QVERIFY(QDir(manager->storagePath(QStringLiteral("workshop"))).exists());
        QVERIFY(QDir(manager->storagePath(kDefault)).exists());
        QCOMPARE(manager->profile(kDefault)->storageName(), QStringLiteral("w1_p-default"));

        // The profile with the id "default" is removed like any other.
        manager->removeProfile(kDefault);
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(manager->storagePath(kDefault)).exists(), 15000);
    }

    // profileRemoved() comes before anything is released, and only for ids
    // that have a folder of their own.
    void removeProfileTellsTheViewsFirst()
    {
        QPointer<QWebEngineProfile> work = manager->profile(QStringLiteral("work"));
        const QString folder = manager->storagePath(QStringLiteral("work"));
        QStringList removed;
        bool aliveWhenTold = false;
        connect(manager.get(), &ProfileManager::profileRemoved, this, [&](const QString &id) {
            removed << id;
            aliveWhenTold = work && QDir(folder).exists() && manager->profile(id) == work.data();
        });
        manager->removeProfile(QString());
        manager->removeProfile(QStringLiteral("../x"));
        QVERIFY(removed.isEmpty());

        manager->removeProfile(QStringLiteral("work"));
        QCOMPARE(removed, QStringList{QStringLiteral("work")});
        QVERIFY(aliveWhenTold);
        disconnect(manager.get(), &ProfileManager::profileRemoved, this, nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(folder).exists(), 15000);
    }

    // A released profile is deleted only once its last page is gone, and
    // its folder removed after that. Meanwhile, and until the folder is
    // gone, profile() gives the temporary profile that keeps nothing, not
    // a new profile over the folder.
    void removedProfileWaitsForItsPages()
    {
        QPointer<QWebEngineProfile> work = manager->profile(QStringLiteral("work"));
        const QString folder = manager->storagePath(QStringLiteral("work"));
        auto page = std::make_unique<WebPage>(work.data());
        QCOMPARE(pagesUsing(work), 1);

        manager->removeProfile(QStringLiteral("work"));
        QWebEngineProfile *standIn = manager->profile(QStringLiteral("work"));
        QVERIFY(standIn != work.data());
        QVERIFY(standIn->isOffTheRecord());
        // The cache clear ends long before this; the page still holds it.
        QTest::qWait(1500);
        QVERIFY(work);
        QVERIFY(QDir(folder).exists());
        QCOMPARE(manager->profile(QStringLiteral("work")), standIn);

        page.reset();
        QTRY_VERIFY_WITH_TIMEOUT(work.isNull(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(folder).exists(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(!manager->profile(QStringLiteral("work"))->isOffTheRecord(), 5000);
        QWebEngineProfile *fresh = manager->profile(QStringLiteral("work"));
        QCOMPARE(fresh->storageName(), QStringLiteral("w1_p-work"));
    }

    // An id that is not a plain name maps to the default's folder, which it
    // must not clear.
    void clearProfileIgnoresIdsThatAreNoPlainName()
    {
        QPointer<QWebEngineProfile> standard = manager->profile(kDefault);
        QSignalSpy clearing(manager.get(), &ProfileManager::profileClearing);
        manager->clearProfile(QStringLiteral("../x"));
        manager->clearProfile(QStringLiteral("a/b"));
        QCOMPARE(clearing.count(), 0);
        QVERIFY(!manager->isClearing(kDefault));
        QTest::qWait(200);
        QVERIFY(standard);
        QCOMPARE(manager->profile(kDefault), standard.data());
        QVERIFY(QDir(manager->storagePath(kDefault)).exists());
    }

    // Clearing a profile deletes its data and keeps the profile: views are
    // told to drop their pages first, and may make them again at the end.
    // Meanwhile the profile is a temporary one that keeps nothing.
    void clearProfileEmptiesItsFolder()
    {
        QWebEngineProfile *defaultProfile = manager->profile(kDefault);
        {
            CookieNames before(defaultProfile);
            QVERIFY(before.load());
            before.set("session");
            QVERIFY(before.waitFor(QStringLiteral("session")));
        }
        const QString folder = manager->storagePath(kDefault);
        QVERIFY(QDir(folder).exists());

        QSignalSpy clearing(manager.get(), &ProfileManager::profileClearing);
        QSignalSpy cleared(manager.get(), &ProfileManager::profileCleared);
        QPointer<QWebEngineProfile> released(defaultProfile);
        manager->clearProfile(QString());
        QCOMPARE(clearing.count(), 1);
        QCOMPARE(clearing.at(0).at(0).toString(), kDefault);
        QVERIFY(manager->isClearing(kDefault));
        QVERIFY(manager->isClearing(QString()));
        QVERIFY(!manager->isClearing(QStringLiteral("other")));
        QWebEngineProfile *standIn = manager->profile(kDefault);
        QVERIFY(standIn->isOffTheRecord());
        QVERIFY(!standIn->httpUserAgent().contains(QLatin1String("QtWebEngine")));
        QVERIFY(standIn->settings()->testAttribute(QWebEngineSettings::PluginsEnabled));
        // A second request while it runs does nothing more.
        manager->clearProfile(kDefault);
        QCOMPARE(clearing.count(), 1);

        QTRY_COMPARE_WITH_TIMEOUT(cleared.count(), 1, 15000);
        QCOMPARE(cleared.at(0).at(0).toString(), kDefault);
        QVERIFY(released.isNull());
        QVERIFY(!QDir(folder).exists());
        QVERIFY(!manager->isClearing(kDefault));

        // The profile comes back empty, in its own folder, and can be cleared
        // again.
        QWebEngineProfile *again = manager->profile(kDefault);
        QVERIFY(!again->isOffTheRecord());
        QCOMPARE(again->storageName(), QStringLiteral("w1_p-default"));
        {
            // Setting a cookie loads all of them; the old one is not among them.
            CookieNames after(again);
            QVERIFY(after.load());
            after.set("fresh");
            QVERIFY(after.waitFor(QStringLiteral("fresh")));
            QVERIFY2(!after.names.contains(QStringLiteral("session")), qPrintable(joined(after.names)));
        }
        manager->clearProfile(kDefault);
        QTRY_COMPARE_WITH_TIMEOUT(cleared.count(), 2, 15000);
    }

    // The test answers where a download goes: the suggested path is in the
    // download folder, and the file arrives where the answer says.
    void downloadGoesWhereTheAnswerSays()
    {
        const QString source = QDir(root->path()).filePath(QStringLiteral("source.bin"));
        QVERIFY(writeFile(source, "downloaded content"));
        const QString target = QDir(root->path()).filePath(QStringLiteral("saved/answer.bin"));
        QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));

        QStringList suggestions;
        manager->setAskWhereToSave(true);
        manager->setDownloadPath([&](const QString &suggested) {
            suggestions << suggested;
            return target;
        });
        QWebEngineProfile *profile = manager->profile(kDefault);
        QPointer<QWebEngineDownloadRequest> request;
        connect(profile, &QWebEngineProfile::downloadRequested, this,
                [&request](QWebEngineDownloadRequest *download) { request = download; });

        CookieNames page(profile);
        QVERIFY(page.load());
        page.page()->download(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(request, 10000);
        QCOMPARE(suggestions.size(), 1);
        QCOMPARE(QFileInfo(suggestions.at(0)).fileName(), QStringLiteral("source.bin"));
        QCOMPARE(normalized(QFileInfo(suggestions.at(0)).absolutePath()),
                 normalized(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)));
        QTRY_VERIFY_WITH_TIMEOUT(request->isFinished(), 10000);
        QCOMPARE(request->state(), QWebEngineDownloadRequest::DownloadCompleted);
        QFile saved(target);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), QByteArray("downloaded content"));
        disconnect(profile, &QWebEngineProfile::downloadRequested, this, nullptr);
    }

    // An empty answer cancels the download. So does the default answer
    // when the page has no window to show the dialog on.
    void emptyAnswerCancels()
    {
        const QString source = QDir(root->path()).filePath(QStringLiteral("source.bin"));
        QVERIFY(writeFile(source, "content"));
        QWebEngineProfile *profile = manager->profile(kDefault);
        // The states the requests had once the manager answered them.
        QList<QWebEngineDownloadRequest::DownloadState> states;
        connect(profile, &QWebEngineProfile::downloadRequested, this,
                [&states](QWebEngineDownloadRequest *download) { states << download->state(); });
        CookieNames page(profile);
        QVERIFY(page.load());

        int asked = 0;
        manager->setAskWhereToSave(true);
        manager->setDownloadPath([&asked](const QString &) {
            ++asked;
            return QString();
        });
        page.page()->download(QUrl::fromLocalFile(source));
        QTRY_COMPARE_WITH_TIMEOUT(states.size(), 1, 10000);
        QCOMPARE(asked, 1);
        QCOMPARE(states.at(0), QWebEngineDownloadRequest::DownloadCancelled);

        manager->setDownloadPath({});
        page.page()->download(QUrl::fromLocalFile(source));
        QTRY_COMPARE_WITH_TIMEOUT(states.size(), 2, 10000);
        QCOMPARE(states.at(1), QWebEngineDownloadRequest::DownloadCancelled);
        QCOMPARE(asked, 1);
        disconnect(profile, &QWebEngineProfile::downloadRequested, this, nullptr);
    }

    // By default a download asks nothing: it goes straight to the download
    // folder, and a second one of the same name gets " (1)", as in Chrome.
    void downloadGoesStraightToTheFolder()
    {
        const QString source = QDir(root->path()).filePath(QStringLiteral("source.bin"));
        QVERIFY(writeFile(source, "content"));
        const QString folder = QDir(root->path()).filePath(QStringLiteral("Downloads"));
        QVERIFY(!manager->asksWhereToSave());
        manager->setDownloadFolder(folder);
        QCOMPARE(manager->downloadFolder(), folder);
        int asked = 0;
        manager->setDownloadPath([&asked](const QString &) {
            ++asked;
            return QString();
        });
        QList<QPointer<QWebEngineDownloadRequest>> requests;
        connect(manager.get(), &ProfileManager::downloadAccepted, this,
                [&requests](QWebEngineDownloadRequest *download) { requests << download; });
        CookieNames page(manager->profile(kDefault));
        QVERIFY(page.load());

        page.page()->download(QUrl::fromLocalFile(source));
        page.page()->download(QUrl::fromLocalFile(source));
        QTRY_COMPARE_WITH_TIMEOUT(requests.size(), 2, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(requests.at(0) && requests.at(0)->isFinished(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(requests.at(1) && requests.at(1)->isFinished(), 10000);
        QCOMPARE(asked, 0);
        QStringList names = QDir(folder).entryList(QDir::Files);
        names.sort();
        QCOMPARE(names, (QStringList{QStringLiteral("source (1).bin"), QStringLiteral("source.bin")}));
        disconnect(manager.get(), &ProfileManager::downloadAccepted, this, nullptr);
    }

    // A chosen folder that is missing is made; one that cannot be made
    // gives way to the system's folder.
    void chosenDownloadFolder()
    {
        const QString missing = QDir(root->path()).filePath(QStringLiteral("new/folder"));
        manager->setDownloadFolder(missing);
        QCOMPARE(manager->downloadFolder(), missing);
        QVERIFY(QFileInfo(missing).isDir());

        const QString blocker = QDir(root->path()).filePath(QStringLiteral("a-file"));
        QVERIFY(writeFile(blocker, "x"));
        manager->setDownloadFolder(QDir(blocker).filePath(QStringLiteral("inside")));
        QCOMPARE(manager->downloadFolder(), systemDownloadFolder());
        manager->setDownloadFolder(QString());
        QCOMPARE(manager->downloadFolder(), systemDownloadFolder());
    }

    void uniqueDownloadPathNumbersTakenNames()
    {
        QSet<QString> taken;
        const auto isTaken = [&taken](const QString &path) { return taken.contains(path); };
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral("a.zip"), isTaken), QStringLiteral("/d/a.zip"));
        taken << QStringLiteral("/d/a.zip") << QStringLiteral("/d/a (1).zip");
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral("a.zip"), isTaken),
                 QStringLiteral("/d/a (2).zip"));
        taken << QStringLiteral("/d/b.tar.gz") << QStringLiteral("/d/README") << QStringLiteral("/d/.env")
              << QStringLiteral("/d/download") << QStringLiteral("/d/v1.2 %1.txt");
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral("b.tar.gz"), isTaken),
                 QStringLiteral("/d/b (1).tar.gz"));
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral("README"), isTaken),
                 QStringLiteral("/d/README (1)"));
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral(".env"), isTaken),
                 QStringLiteral("/d/.env (1)"));
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QString(), isTaken), QStringLiteral("/d/download (1)"));
        QCOMPARE(uniqueDownloadPath(QStringLiteral("/d"), QStringLiteral("v1.2 %1.txt"), isTaken),
                 QStringLiteral("/d/v1.2 %1 (1).txt"));
    }

    // The manager is destroyed right after removeProfile, while the released
    // profile still clears its cache. It must wait for that, not crash.
    void managerGoesRightAfterRemoveProfile()
    {
        QPointer<QWebEngineProfile> profile = manager->profile(QStringLiteral("a"));
        {
            CookieNames inA(profile);
            QVERIFY(inA.load());
        }
        manager->removeProfile(QStringLiteral("a"));
        manager.reset();
        QVERIFY(profile.isNull());
    }

    void profilesGoWithTheManager()
    {
        QPointer<QWebEngineProfile> profile = manager->profile(QStringLiteral("a"));
        QVERIFY(profile);
        manager.reset();
        QVERIFY(profile.isNull());
    }
};

MP_WEB_TEST_MAIN(TestProfileManager)
#include "tst_profile_manager.moc"
