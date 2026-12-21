// Tests WindowPlaceLog: a line per event with the window's place and the
// screens, and the file kept below its size by moving it to <file>.1.
#include "ui/WindowPlaceLog.h"

#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

using namespace mirantepages;

namespace {

QStringList readLines(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

} // namespace

class TestWindowPlaceLog : public QObject {
    Q_OBJECT

private slots:
    void recordsTheEventAndThePlace()
    {
        QTemporaryDir dir;
        QWidget window;
        window.setGeometry(QRect(120, 90, 400, 300));
        // In a folder that does not exist yet.
        const QString path = dir.filePath(QStringLiteral("logs/window-places.log"));
        WindowPlaceLog log(path, &window);
        log.record(QStringLiteral("hiding to the tray"));

        const QStringList lines = readLines(path);
        QCOMPARE(lines.size(), 1);
        const QString &line = lines.front();
        QVERIFY(line.contains(QStringLiteral(" hiding to the tray | window hidden geometry (120,90 400x300)")));
        QVERIFY(line.contains(QStringLiteral(" | screens ") + QGuiApplication::primaryScreen()->name()));
        QVERIFY(line.endsWith(QStringLiteral(" primary")));
    }

    void anotherFileStartsPastTheSize()
    {
        QTemporaryDir dir;
        QWidget window;
        const QString path = dir.filePath(QStringLiteral("window-places.log"));
        WindowPlaceLog log(path, &window, 100);
        log.record(QStringLiteral("first"));
        log.record(QStringLiteral("second"));
        QCOMPARE(readLines(path).size(), 1);
        QVERIFY(readLines(path).front().contains(QStringLiteral(" second | ")));
        QVERIFY(readLines(path + QStringLiteral(".1")).front().contains(QStringLiteral(" first | ")));
    }
};

QTEST_MAIN(TestWindowPlaceLog)
#include "tst_window_place_log.moc"
