// Tests WebPage: which permissions are asked, how new windows are handled, a
// target="_blank" link that reaches newTabRequested, a Shift+click that
// reaches browserRequested, a sign-in popup in a
// LoginDialog, the size of that dialog, and the count of pages per profile. Pages load files in a temporary
// folder, in a profile that keeps nothing.
#include "web/LoginDialog.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QWebEngineProfile>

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

bool load(QWebEnginePage *page, const QUrl &url)
{
    QSignalSpy loaded(page, &QWebEnginePage::loadFinished);
    page->load(url);
    return loaded.wait(10000) && loaded.at(0).at(0).toBool();
}

LoginDialog *openLoginDialog()
{
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        if (auto *dialog = qobject_cast<LoginDialog *>(widget); dialog && dialog->isVisible())
            return dialog;
    }
    return nullptr;
}

} // namespace

class TestWebPage : public QObject {
    Q_OBJECT

private:
    // Off the record: the profile keeps nothing on disk.
    std::unique_ptr<QWebEngineProfile> profile;
    QTemporaryDir dir;

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
    }

    void cleanupTestCase() { profile.reset(); }

    void permissions_data()
    {
        using Type = QWebEnginePermission::PermissionType;
        QTest::addColumn<Type>("type");
        QTest::addColumn<bool>("asked");
        QTest::newRow("clipboard") << Type::ClipboardReadWrite << true;
        QTest::newRow("notifications") << Type::Notifications << false;
        QTest::newRow("microphone") << Type::MediaAudioCapture << false;
        QTest::newRow("camera") << Type::MediaVideoCapture << false;
        QTest::newRow("camera and microphone") << Type::MediaAudioVideoCapture << false;
        QTest::newRow("screen") << Type::DesktopVideoCapture << false;
        QTest::newRow("screen and sound") << Type::DesktopAudioVideoCapture << false;
        QTest::newRow("location") << Type::Geolocation << false;
        QTest::newRow("mouse lock") << Type::MouseLock << false;
        QTest::newRow("local fonts") << Type::LocalFontsAccess << false;
        QTest::newRow("unsupported") << Type::Unsupported << false;
    }

    void permissions()
    {
        QFETCH(QWebEnginePermission::PermissionType, type);
        QFETCH(bool, asked);
        QCOMPARE(permissionHandling(type), asked ? PermissionHandling::Ask : PermissionHandling::Deny);
    }

    void newWindows()
    {
        QCOMPARE(classifyNewWindow(QWebEngineNewWindowRequest::InNewDialog), NewWindow::LoginPopup);
        QCOMPARE(classifyNewWindow(QWebEngineNewWindowRequest::InNewWindow), NewWindow::Browser);
        QCOMPARE(classifyNewWindow(QWebEngineNewWindowRequest::InNewTab), NewWindow::TemporaryTab);
        QCOMPARE(classifyNewWindow(QWebEngineNewWindowRequest::InNewBackgroundTab), NewWindow::TemporaryTab);
    }

    void newTabsShow()
    {
        // A middle click asks for a background tab, and shows it.
        QVERIFY(showsNewTab(QWebEngineNewWindowRequest::InNewBackgroundTab, Qt::NoModifier));
        QVERIFY(showsNewTab(QWebEngineNewWindowRequest::InNewBackgroundTab, Qt::ControlModifier));
        // Shift+middle click asks for a new tab, and leaves it behind.
        QVERIFY(!showsNewTab(QWebEngineNewWindowRequest::InNewTab, Qt::ShiftModifier));
        QVERIFY(!showsNewTab(QWebEngineNewWindowRequest::InNewTab, Qt::ShiftModifier | Qt::ControlModifier));
        // target="_blank" shows.
        QVERIFY(showsNewTab(QWebEngineNewWindowRequest::InNewTab, Qt::NoModifier));
    }

    void loginDialogSizes()
    {
        const QSize screen(1920, 1080);
        // At least 500 by 600.
        QCOMPARE(loginDialogSize(QSize(), screen), QSize(500, 600));
        QCOMPARE(loginDialogSize(QSize(300, 200), screen), QSize(500, 600));
        QCOMPARE(loginDialogSize(QSize(800, 400), screen), QSize(800, 600));
        QCOMPARE(loginDialogSize(QSize(700, 900), screen), QSize(700, 900));
        // No larger than the screen.
        QCOMPARE(loginDialogSize(QSize(3000, 2000), screen), screen);
        QCOMPARE(loginDialogSize(QSize(), QSize(400, 500)), QSize(400, 500));
        // Without a screen size, only the minimum applies.
        QCOMPARE(loginDialogSize(QSize(3000, 2000), QSize()), QSize(3000, 2000));
    }

    // A link with target="_blank" asks for a new tab. The receiver opens it
    // in a page of its own, which then loads the link's address.
    void blankLinkRequestsANewTab()
    {
        const QString target = dir.filePath(QStringLiteral("target.html"));
        const QString opener = dir.filePath(QStringLiteral("opener.html"));
        QVERIFY(writeFile(target, "<html><head><title>Target</title></head><body>target</body></html>"));
        QVERIFY(writeFile(opener, "<html><body><a id=\"link\" href=\"target.html\" target=\"_blank\">open</a>"
                                  "</body></html>"));

        WebPage page(profile.get());
        QVERIFY(load(&page, QUrl::fromLocalFile(opener)));

        QUrl requested;
        QWebEngineNewWindowRequest::DestinationType destination = QWebEngineNewWindowRequest::InNewDialog;
        auto opened = std::make_unique<WebPage>(profile.get());
        QSignalSpy openedLoaded(opened.get(), &QWebEnginePage::loadFinished);
        connect(&page, &WebPage::newTabRequested, this, [&](QWebEngineNewWindowRequest &request) {
            requested = request.requestedUrl();
            destination = request.destination();
            request.openIn(opened.get());
        });

        page.runJavaScript(QStringLiteral("document.getElementById('link').click();"));
        QTRY_VERIFY_WITH_TIMEOUT(requested.isValid(), 10000);
        QCOMPARE(requested, QUrl::fromLocalFile(target));
        QCOMPARE(classifyNewWindow(destination), NewWindow::TemporaryTab);
        QTRY_COMPARE_WITH_TIMEOUT(opened->title(), QStringLiteral("Target"), 10000);
        QVERIFY(!openLoginDialog());
    }

    // Shift+click asks for a new window, as Open Link in New Window does: the
    // page hands its address over for the browser and opens no tab.
    void shiftClickRequestsTheBrowser()
    {
        const QString target = dir.filePath(QStringLiteral("window.html"));
        const QString opener = dir.filePath(QStringLiteral("shift.html"));
        QVERIFY(writeFile(target, "<html><body>window</body></html>"));
        QVERIFY(writeFile(opener, "<html><body><a id=\"link\" href=\"window.html\">open</a></body></html>"));

        WebPage page(profile.get());
        QVERIFY(load(&page, QUrl::fromLocalFile(opener)));
        int newTab = 0;
        connect(&page, &WebPage::newTabRequested, this, [&newTab](QWebEngineNewWindowRequest &) { ++newTab; });
        QSignalSpy browser(&page, &WebPage::browserRequested);

        page.runJavaScript(QStringLiteral(
            "document.getElementById('link').dispatchEvent("
            "new MouseEvent('click', {bubbles: true, cancelable: true, shiftKey: true}));"));
        QTRY_COMPARE_WITH_TIMEOUT(browser.size(), 1, 10000);
        QCOMPARE(browser.at(0).at(0).toUrl(), QUrl::fromLocalFile(target));
        QCOMPARE(newTab, 0);
        QCOMPARE(page.url(), QUrl::fromLocalFile(opener));
        QVERIFY(!openLoginDialog());
    }

    // Without a receiver, the request is dropped and nothing opens.
    void requestWithoutReceiverIsDropped()
    {
        const QString opener = dir.filePath(QStringLiteral("drop.html"));
        QVERIFY(writeFile(opener, "<html><body><a id=\"link\" href=\"drop.html\" target=\"_blank\">open</a>"
                                  "</body></html>"));
        WebPage page(profile.get());
        QVERIFY(load(&page, QUrl::fromLocalFile(opener)));
        int requested = 0;
        connect(&page, &QWebEnginePage::newWindowRequested, this,
                [&requested](QWebEngineNewWindowRequest &) { ++requested; });
        page.runJavaScript(QStringLiteral("document.getElementById('link').click();"));
        QTRY_COMPARE_WITH_TIMEOUT(requested, 1, 10000);
        QTest::qWait(200);
        QVERIFY(!openLoginDialog());
    }

    // A window opened with a size, as OAuth sign-in does, opens in a
    // LoginDialog that closes when its page calls window.close().
    void popupOpensALoginDialog()
    {
        const QString popup = dir.filePath(QStringLiteral("popup.html"));
        const QString opener = dir.filePath(QStringLiteral("signin.html"));
        QVERIFY(writeFile(popup, "<html><head><title>Popup</title></head><body>popup</body></html>"));
        QVERIFY(writeFile(opener, "<html><body>opener</body></html>"));

        WebPage page(profile.get());
        QVERIFY(load(&page, QUrl::fromLocalFile(opener)));
        int newTab = 0;
        connect(&page, &WebPage::newTabRequested, this, [&newTab](QWebEngineNewWindowRequest &) { ++newTab; });
        page.runJavaScript(
            QStringLiteral("window.popup = window.open('popup.html', 'signin', 'width=520,height=640');"));

        QTRY_VERIFY_WITH_TIMEOUT(openLoginDialog(), 10000);
        QPointer<LoginDialog> dialog = openLoginDialog();
        QCOMPARE(newTab, 0);
        QCOMPARE(dialog->page()->profile(), profile.get());
        QVERIFY(dialog->width() >= 500 && dialog->height() >= 600);
        QTRY_COMPARE_WITH_TIMEOUT(dialog->windowTitle(), QStringLiteral("Popup"), 10000);

        page.runJavaScript(QStringLiteral("window.popup.close();"));
        QTRY_VERIFY_WITH_TIMEOUT(dialog.isNull(), 10000);
    }

    // Each WebPage counts for its profile until it is destroyed, a sign-in
    // dialog's too. whenUnused() runs once the last one went.
    void pagesAreCountedPerProfile()
    {
        QWebEngineProfile other;
        QCOMPARE(pagesUsing(&other), 0);
        QCOMPARE(pagesUsing(nullptr), 0);

        int calls = 0;
        whenUnused(&other, this, [&calls] { ++calls; });
        QCOMPARE(calls, 1);

        auto first = std::make_unique<WebPage>(&other);
        auto dialog = std::make_unique<LoginDialog>(&other, QSize());
        QCOMPARE(pagesUsing(&other), 2);
        QCOMPARE(pagesUsing(profile.get()), 0);

        whenUnused(&other, this, [&calls] { ++calls; });
        // A receiver that goes first is not called.
        auto gone = std::make_unique<QObject>();
        whenUnused(&other, gone.get(), [&calls] { calls += 100; });
        gone.reset();

        first.reset();
        QCOMPARE(pagesUsing(&other), 1);
        QCOMPARE(calls, 1);
        dialog.reset();
        QCOMPARE(pagesUsing(&other), 0);
        QCOMPARE(calls, 2);
    }
};

MP_WEB_TEST_MAIN(TestWebPage)
#include "tst_web_page.moc"
