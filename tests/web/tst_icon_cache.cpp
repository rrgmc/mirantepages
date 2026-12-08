// Tests IconCache in a temporary folder: storing an icon and reading it back,
// writes that wait a moment and skip equal icons, the iconChanged signal, the
// file names, ignored input, and a second cache that reads the files of the
// first.
#include "web/IconCache.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPixmap>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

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

    void storeAndReadBack()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("icons"));
        IconCache cache(folder);
        QVERIFY(cache.icon(QStringLiteral("example.com")).isNull());
        // The folder is made only when the first icon is stored.
        QVERIFY(!QDir(folder).exists());

        cache.store(QStringLiteral("Example.com"), filled(Qt::red));
        const QIcon icon = cache.icon(QStringLiteral("example.com"));
        QVERIFY(!icon.isNull());
        QCOMPARE(centre(icon), QColor(Qt::red));

        // The file is written a moment later, or by flush().
        const QString path = QDir(folder).filePath(QStringLiteral("example.com.png"));
        QVERIFY(!QFile::exists(path));
        cache.flush();
        QVERIFY(QFile::exists(path));
        // Big enough for a 2x screen.
        QImage image(path);
        QCOMPARE(image.size(), QSize(64, 64));

        // Storing again replaces the icon.
        cache.store(QStringLiteral("example.com"), filled(Qt::blue));
        QCOMPARE(centre(cache.icon(QStringLiteral("example.com"))), QColor(Qt::blue));
        cache.flush();
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::blue));

        // A small icon is kept at its own size.
        cache.store(QStringLiteral("small.example"), filled(Qt::red, 16));
        cache.flush();
        QCOMPARE(QImage(QDir(folder).filePath(QStringLiteral("small.example.png"))).size(), QSize(16, 16));
    }

    // Changes close together are written once, after a moment; an icon
    // equal to the one written is not written again.
    void writesOnceAfterAMoment()
    {
        QTemporaryDir dir;
        IconCache cache(dir.path());
        const QString path = QDir(dir.path()).filePath(QStringLiteral("example.com.png"));
        cache.store(QStringLiteral("example.com"), filled(Qt::red));
        cache.store(QStringLiteral("example.com"), filled(Qt::green));
        QVERIFY(!QFile::exists(path));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(path), 5000);
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::green));

        QVERIFY(QFile::remove(path));
        cache.store(QStringLiteral("example.com"), filled(Qt::green));
        cache.flush();
        QVERIFY(!QFile::exists(path));

        // A change after that is written again, also by the destructor.
        {
            IconCache other(dir.path());
            other.store(QStringLiteral("example.com"), filled(Qt::blue));
        }
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::blue));
    }

    // iconChanged tells a new host, and a host whose image changed, once.
    void reportsChangedIcons()
    {
        QTemporaryDir dir;
        IconCache cache(dir.filePath(QStringLiteral("icons")));
        QSignalSpy spy(&cache, &IconCache::iconChanged);
        cache.store(QStringLiteral("Example.com"), filled(Qt::red));
        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("example.com"));
        cache.store(QStringLiteral("example.com"), filled(Qt::red));
        QCOMPARE(spy.size(), 1);
        cache.store(QStringLiteral("example.com"), filled(Qt::blue));
        QCOMPARE(spy.size(), 2);
        cache.store(QStringLiteral("example.com"), QIcon());
        QCOMPARE(spy.size(), 2);
    }

    void ignoresEmptyInput()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("icons"));
        IconCache cache(folder);
        cache.store(QString(), filled(Qt::red));
        cache.store(QStringLiteral("example.com"), QIcon());
        QVERIFY(cache.icon(QString()).isNull());
        QVERIFY(cache.icon(QStringLiteral("example.com")).isNull());
        QVERIFY(!QDir(folder).exists());
    }

    void secondCacheReadsTheFiles()
    {
        QTemporaryDir dir;
        {
            IconCache first(dir.path());
            first.store(QStringLiteral("one.example"), filled(Qt::green));
        }
        IconCache second(dir.path());
        const QIcon icon = second.icon(QStringLiteral("one.example"));
        QVERIFY(!icon.isNull());
        QCOMPARE(centre(icon), QColor(Qt::green));
        QVERIFY(second.icon(QStringLiteral("two.example")).isNull());

        // A file that is not an image gives no icon.
        QFile broken(QDir(dir.path()).filePath(QStringLiteral("broken.example.png")));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("not a png");
        broken.close();
        QVERIFY(second.icon(QStringLiteral("broken.example")).isNull());
    }
};

QTEST_MAIN(TestIconCache)
#include "tst_icon_cache.moc"
