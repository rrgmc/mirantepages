// Tests the window icon's PNG files, which the platform library compiles in.
// tst_app_icon_windows_linux.cpp tests platform::setAppIcon().
#include <QImage>
#include <QTest>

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
};

QTEST_MAIN(TestAppIcon)
#include "tst_app_icon.moc"
