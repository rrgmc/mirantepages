// Tests the window icon's PNG files, which the platform library compiles in,
// and platform::setAppIcon().
#include "platform/AppIcon.h"

#include <QApplication>
#include <QIcon>
#include <QImage>
#include <QTest>

using namespace mirantepages;

class TestAppIcon : public QObject {
    Q_OBJECT
private slots:
    void eachSizeIsCompiledIn_data()
    {
        QTest::addColumn<int>("size");
        for (const int size : {16, 24, 32, 48, 64, 128, 256, 512})
            QTest::addRow("%d", size) << size;
    }

    void eachSizeIsCompiledIn()
    {
        QFETCH(int, size);
        const QImage image(QStringLiteral(":/app/mirantepages-%1.png").arg(size));
        QVERIFY(!image.isNull());
        QCOMPARE(image.size(), QSize(size, size));
    }

    void setsTheWindowIcon()
    {
#if defined(Q_OS_MACOS)
        QSKIP("On macOS the bundle's .icns is the icon.");
#else
        platform::setAppIcon();
        QVERIFY(QApplication::windowIcon().availableSizes().contains(QSize(32, 32)));
#endif
    }
};

QTEST_MAIN(TestAppIcon)
#include "tst_app_icon.moc"
