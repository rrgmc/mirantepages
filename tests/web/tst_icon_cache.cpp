// Tests IconCache in a temporary folder: storing an icon and reading it back,
// pages that keep their own icons apart from their host's, writes that wait
// a moment and skip equal icons, the iconChanged signal, the file names,
// ignored input, and a second cache that reads the files of the first.
#include "web/IconCache.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPixmap>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace mirantepages;

namespace {

QIcon filled(const QColor &colour, int size = 64)
{
    QPixmap pixmap(size, size);
    pixmap.fill(colour);
    return QIcon(pixmap);
}

QColor centre(const QIcon &icon)
{
    return icon.pixmap(QSize(32, 32)).toImage().pixelColor(16, 16);
}

} // namespace

class TestIconCache : public QObject {
    Q_OBJECT

private slots:
    void fileNames()
    {
        QCOMPARE(IconCache::fileName(QStringLiteral("example.com")), QStringLiteral("example.com.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("Mail.Example-1.COM")), QStringLiteral("mail.example-1.com.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("a/b\\c:d")), QStringLiteral("a_b_c_d.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("[::1]")), QStringLiteral("___1_.png"));
        // Names that Windows keeps for devices, also with an extension.
        QCOMPARE(IconCache::fileName(QStringLiteral("con")), QStringLiteral("_con.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("NUL")), QStringLiteral("_nul.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("com1.example")), QStringLiteral("_com1.example.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("lpt9")), QStringLiteral("_lpt9.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("console.example")), QStringLiteral("console.example.png"));
        QCOMPARE(IconCache::fileName(QStringLiteral("www.con")), QStringLiteral("www.con.png"));
    }

    void pageFileNames()
    {
        const QString page = IconCache::pageFileName(QUrl(QStringLiteral("https://example.com/a/b?q=1")));
        QVERIFY(page.endsWith(QStringLiteral(".png")));
        QCOMPARE(page.size(), 40 + 4);
        // The scheme, user, fragment, trailing "/" and the host's case do
        // not count.
        for (const char *same : {"http://example.com/a/b?q=1", "https://user@EXAMPLE.com/a/b?q=1#top",
                                 "https://example.com/a/b/?q=1"})
            QCOMPARE(IconCache::pageFileName(QUrl(QString::fromLatin1(same))), page);
        // The path, query and port do.
        for (const char *other : {"https://example.com/a/c?q=1", "https://example.com/a/b?q=2",
                                  "https://example.com:8443/a/b?q=1", "https://other.example/a/b?q=1"})
            QVERIFY(IconCache::pageFileName(QUrl(QString::fromLatin1(other))) != page);
    }

    void storeAndReadBack()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("icons"));
        IconCache cache(folder);
        const QUrl home(QStringLiteral("https://Example.com/"));
        QVERIFY(cache.icon(home).isNull());
        // The folder is made only when the first icon is stored.
        QVERIFY(!QDir(folder).exists());

        cache.store(home, filled(Qt::red));
        const QIcon icon = cache.icon(QUrl(QStringLiteral("https://example.com/")));
        QVERIFY(!icon.isNull());
        QCOMPARE(centre(icon), QColor(Qt::red));
        QCOMPARE(centre(cache.hostIcon(QStringLiteral("example.com"))), QColor(Qt::red));

        // The files are written a moment later, or by flush().
        const QString hostPath = QDir(folder).filePath(QStringLiteral("hosts/example.com.png"));
        const QString pagePath = QDir(folder).filePath(QStringLiteral("pages/") + IconCache::pageFileName(home));
        QVERIFY(!QFile::exists(hostPath));
        cache.flush();
        QVERIFY(QFile::exists(hostPath));
        QVERIFY(QFile::exists(pagePath));
        // Big enough for a 2x screen.
        QCOMPARE(QImage(pagePath).size(), QSize(64, 64));

        // Storing again replaces the icon.
        cache.store(home, filled(Qt::blue));
        QCOMPARE(centre(cache.icon(home)), QColor(Qt::blue));
        cache.flush();
        QCOMPARE(QImage(pagePath).pixelColor(16, 16), QColor(Qt::blue));

        // A small icon is kept at its own size.
        const QUrl small(QStringLiteral("https://small.example/"));
        cache.store(small, filled(Qt::red, 16));
        cache.flush();
        QCOMPARE(QImage(QDir(folder).filePath(QStringLiteral("pages/") + IconCache::pageFileName(small))).size(),
                 QSize(16, 16));
    }

    // A page that shows its state in its icon, as a GitHub repository with
    // a failed CI run, keeps that icon to itself: the host's icon, which
    // pages that never loaded show, is its first page's, and only its home
    // page replaces it.
    void pagesKeepTheirOwnIcons()
    {
        QTemporaryDir dir;
        IconCache cache(dir.path());
        const QUrl first(QStringLiteral("https://github.com/one/passing"));
        const QUrl failing(QStringLiteral("https://github.com/two/failing"));
        const QUrl never(QStringLiteral("https://github.com/three/never-loaded"));
        cache.store(first, filled(Qt::green));
        cache.store(failing, filled(Qt::red));
        QCOMPARE(centre(cache.icon(first)), QColor(Qt::green));
        QCOMPARE(centre(cache.icon(failing)), QColor(Qt::red));
        QCOMPARE(centre(cache.icon(never)), QColor(Qt::green));

        // The home page replaces the host's icon, but no page's own.
        cache.store(QUrl(QStringLiteral("https://github.com")), filled(Qt::blue));
        QCOMPARE(centre(cache.icon(never)), QColor(Qt::blue));
        QCOMPARE(centre(cache.icon(first)), QColor(Qt::green));
        QCOMPARE(centre(cache.icon(failing)), QColor(Qt::red));

        // Another host is apart.
        QVERIFY(cache.icon(QUrl(QStringLiteral("https://gitlab.com/x"))).isNull());
    }

    // Changes close together are written once, after a moment; an icon
    // equal to the one written is not written again.
    void writesOnceAfterAMoment()
    {
        QTemporaryDir dir;
        IconCache cache(dir.path());
        const QUrl page(QStringLiteral("https://example.com/a"));
        const QString path = QDir(dir.path()).filePath(QStringLiteral("pages/") + IconCache::pageFileName(page));
        cache.store(page, filled(Qt::red));
        cache.store(page, filled(Qt::green));
        QVERIFY(!QFile::exists(path));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(path), 5000);
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::green));

        QVERIFY(QFile::remove(path));
        cache.store(page, filled(Qt::green));
        cache.flush();
        QVERIFY(!QFile::exists(path));

        // A change after that is written again, also by the destructor.
        {
            IconCache other(dir.path());
            other.store(page, filled(Qt::blue));
        }
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::blue));
    }

    // iconChanged tells the host of a new icon, and of an image that
    // changed, once.
    void reportsChangedIcons()
    {
        QTemporaryDir dir;
        IconCache cache(dir.filePath(QStringLiteral("icons")));
        QSignalSpy spy(&cache, &IconCache::iconChanged);
        const QUrl page(QStringLiteral("https://Example.com/a"));
        cache.store(page, filled(Qt::red));
        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("example.com"));
        cache.store(page, filled(Qt::red));
        QCOMPARE(spy.size(), 1);
        cache.store(page, filled(Qt::blue));
        QCOMPARE(spy.size(), 2);
        cache.store(page, QIcon());
        QCOMPARE(spy.size(), 2);
        // Another page of the host, with an icon of its own.
        cache.store(QUrl(QStringLiteral("https://example.com/b")), filled(Qt::blue));
        QCOMPARE(spy.size(), 3);
    }

    void ignoresEmptyInput()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("icons"));
        IconCache cache(folder);
        cache.store(QUrl(), filled(Qt::red));
        cache.store(QUrl(QStringLiteral("about:blank")), filled(Qt::red));
        cache.store(QUrl(QStringLiteral("https://example.com/")), QIcon());
        QVERIFY(cache.icon(QUrl()).isNull());
        QVERIFY(cache.hostIcon(QString()).isNull());
        QVERIFY(cache.icon(QUrl(QStringLiteral("https://example.com/"))).isNull());
        QVERIFY(!QDir(folder).exists());
    }

    void secondCacheReadsTheFiles()
    {
        QTemporaryDir dir;
        const QUrl one(QStringLiteral("https://one.example/page"));
        {
            IconCache first(dir.path());
            first.store(one, filled(Qt::green));
        }
        IconCache second(dir.path());
        const QIcon icon = second.icon(one);
        QVERIFY(!icon.isNull());
        QCOMPARE(centre(icon), QColor(Qt::green));
        QCOMPARE(centre(second.icon(QUrl(QStringLiteral("https://one.example/other")))), QColor(Qt::green));
        QVERIFY(second.icon(QUrl(QStringLiteral("https://two.example/"))).isNull());

        // A file that is not an image gives no icon.
        QFile broken(QDir(dir.path()).filePath(QStringLiteral("hosts/broken.example.png")));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("not a png");
        broken.close();
        QVERIFY(second.icon(QUrl(QStringLiteral("https://broken.example/"))).isNull());
    }
};

QTEST_MAIN(TestIconCache)
#include "tst_icon_cache.moc"
