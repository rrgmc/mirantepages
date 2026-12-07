// Tests PageArea: a load that fails shows the message, and Reload loads the
// address that failed; a page that loads shows no message. Pages load files
// in a temporary folder, in a profile that keeps nothing.
#include "web/PageArea.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QFile>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include <memory>

using namespace mirantepages;

namespace {

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(content) == content.size();
}

} // namespace

class TestPageArea : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    QTemporaryDir dir;

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        profile = std::make_unique<QWebEngineProfile>();
    }

    void cleanupTestCase() { profile.reset(); }

    void pageThatLoadsShowsNoMessage()
    {
        const QString path = dir.filePath(QStringLiteral("fine.html"));
        QVERIFY(writeFile(path, "<html><head><title>Fine</title></head><body>fine</body></html>"));
        PageArea area(profile.get());
        QCOMPARE(area.view()->page(), area.page());
        QCOMPARE(area.page()->profile(), profile.get());
        QSignalSpy loaded(area.page(), &QWebEnginePage::loadFinished);
        area.page()->load(QUrl::fromLocalFile(path));
        QVERIFY(loaded.wait(10000));
        QVERIFY(loaded.at(0).at(0).toBool());
        QVERIFY(!area.showsMessage());
        QVERIFY(area.messageText().isEmpty());
    }

    void failedLoadShowsTheMessageAndReloadLoadsItAgain()
    {
        const QString path = dir.filePath(QStringLiteral("later.html"));
        const QUrl url = QUrl::fromLocalFile(path);
        PageArea area(profile.get());

        QSignalSpy loaded(area.page(), &QWebEnginePage::loadFinished);
        area.page()->load(url);
        QVERIFY(loaded.wait(10000));
        QVERIFY(!loaded.at(0).at(0).toBool());
        QTRY_VERIFY_WITH_TIMEOUT(area.showsMessage(), 5000);
        QVERIFY2(area.messageText().contains(url.toDisplayString()), qPrintable(area.messageText()));

        // The file now exists. The Reload button loads the address that
        // failed, and the page replaces the message.
        QVERIFY(writeFile(path, "<html><head><title>Later</title></head><body>later</body></html>"));
        auto *reload = area.findChild<QPushButton *>(QStringLiteral("failureReload"));
        QVERIFY(reload);
        loaded.clear();
        reload->click();
        QTRY_VERIFY_WITH_TIMEOUT(!loaded.isEmpty(), 10000);
        QVERIFY(loaded.at(0).at(0).toBool());
        QVERIFY(!area.showsMessage());
        QCOMPARE(area.page()->title(), QStringLiteral("Later"));
        QCOMPARE(area.page()->url(), url);
    }

    void nullProfileUsesTheDefault()
    {
        PageArea area(nullptr);
        QCOMPARE(area.page()->profile(), QWebEngineProfile::defaultProfile());
    }
};

MP_WEB_TEST_MAIN(TestPageArea)
#include "tst_page_area.moc"
