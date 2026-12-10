// Tests dockKeepsApp: an entry of the Dock's persistent-apps keeps the app
// only when both its bundle identifier and its bundle path match.
#include "platform/DockPins.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariantMap>

using namespace mirantepages;

namespace {

const QString appId = QStringLiteral("com.rrgmc.mirantepages");
const QString appPath = QStringLiteral("/Applications/Mirante Pages.app");

// An entry as the Dock writes it, with a file URL that ends in a slash.
QVariantMap entry(const QString &bundleId, const QString &url, int type = 15)
{
    const QVariantMap fileData{{QStringLiteral("_CFURLString"), url},
                               {QStringLiteral("_CFURLStringType"), type}};
    const QVariantMap tile{{QStringLiteral("bundle-identifier"), bundleId},
                           {QStringLiteral("file-data"), fileData}};
    return {{QStringLiteral("tile-data"), tile}};
}

QString fileUrl(const QString &path) { return QUrl::fromLocalFile(path).toString() + QLatin1Char('/'); }

} // namespace

class TestDockPins : public QObject {
    Q_OBJECT
private slots:
    void keptWhenIdentifierAndPathMatch()
    {
        const QVariantList apps{entry(QStringLiteral("com.apple.Safari"), fileUrl(QStringLiteral("/Applications/Safari.app"))),
                                entry(appId, fileUrl(appPath))};
        QVERIFY(platform::dockKeepsApp(apps, appId, appPath));
    }

    void keptWithAPlainPath()
    {
        QVERIFY(platform::dockKeepsApp({entry(appId, appPath, 0)}, appId, appPath));
    }

    void notKeptWhenOnlyTheIdentifierMatches()
    {
        // A development build has the release build's identifier.
        const QVariantList apps{entry(appId, fileUrl(appPath))};
        QVERIFY(!platform::dockKeepsApp(apps, appId, QStringLiteral("/Users/me/build/dev/src/Mirante Pages.app")));
    }

    void notKeptWhenOnlyThePathMatches()
    {
        QVERIFY(!platform::dockKeepsApp({entry(QStringLiteral("com.example.other"), fileUrl(appPath))}, appId, appPath));
    }

    void keptThroughALink()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString real = dir.filePath(QStringLiteral("Mirante Pages.app"));
        QVERIFY(QDir().mkpath(real));
        const QString link = dir.filePath(QStringLiteral("Link.app"));
        // Windows makes a shortcut, which is not followed.
        if (!QFile::link(real, link) || QFileInfo(link).canonicalFilePath() != QFileInfo(real).canonicalFilePath())
            QSKIP("This system makes no link that paths follow.");
        QVERIFY(platform::dockKeepsApp({entry(appId, fileUrl(link))}, appId, real));
    }

    void unexpectedValuesAreNotKept()
    {
        QVERIFY(!platform::dockKeepsApp({}, appId, appPath));
        QVERIFY(!platform::dockKeepsApp({QStringLiteral("text"), QVariantMap{}}, appId, appPath));
        QVERIFY(!platform::dockKeepsApp({entry(appId, QStringLiteral("https://example.com/"))}, appId, appPath));
        QVERIFY(!platform::dockKeepsApp({entry(appId, QString())}, appId, appPath));
        // A build outside a bundle has no identifier.
        QVERIFY(!platform::dockKeepsApp({entry(QString(), fileUrl(appPath))}, QString(), appPath));
    }
};

QTEST_GUILESS_MAIN(TestDockPins)
#include "tst_dock_pins.moc"
