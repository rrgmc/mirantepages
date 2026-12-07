// Tests IconCache in a temporary folder: storing an icon and reading it back,
// the file names, ignored input, and a second cache that reads the files of
// the first.
#include "web/IconCache.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPixmap>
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

        const QString path = QDir(folder).filePath(QStringLiteral("example.com.png"));
        QVERIFY(QFile::exists(path));
        QImage image(path);
        QCOMPARE(image.size(), QSize(32, 32));

        // Storing again replaces the icon.
        cache.store(QStringLiteral("example.com"), filled(Qt::blue));
        QCOMPARE(centre(cache.icon(QStringLiteral("example.com"))), QColor(Qt::blue));
        QCOMPARE(QImage(path).pixelColor(16, 16), QColor(Qt::blue));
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
