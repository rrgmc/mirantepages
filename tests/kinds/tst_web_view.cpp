// Tests WebView: load and unload keep the current address, also when a
// receiver of loadedChanged() unloads the view at once; Save this page and
// Back to saved; the first address of an item without one; the zoom; the
// mobile version from the config, its column and its reload; the newer
// Chrome version from the config and its reload; the automatic reload; the
// title and icon reaching the context; a page's new window request reaching
// the context; Open in Browser; find; typed text kept while a popup is open;
// whole words selected by a double-click in the address field; Copy Address;
// the busy bar and the turning Reload icon while a page loads; and the pure typedAddress() and sameAddress().
//
// Pages load files in a temporary folder, in a profile that keeps nothing.
// Saved addresses are http or https only, so the tests of saving use a tiny
// HTTP server on 127.0.0.1 that the test runs; nothing leaves the computer.
#include "kinds/web/AddressField.h"
#include "kinds/web/BrowserOnlyView.h"
#include "kinds/web/BusyIndicators.h"
#include "kinds/web/WebView.h"
#include "kinds/web/WordLineEdit.h"
#include "web/ChromeVersion.h"
#include "web/MobileMode.h"
#include "web/PageArea.h"
#include "web/ViewPool.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"
#include "FakeItemContext.h"

#include <QAbstractButton>
#include <QAction>
#include <QBuffer>
#include <QClipboard>
#include <QDate>
#include <QFocusEvent>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QMenu>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include <functional>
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

// Answers every GET with a page titled by its path, such as "Page /a".
class PageServer : public QObject {
public:
    PageServer()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                socket->setParent(this);
                connect(socket, &QTcpSocket::readyRead, socket, [socket] { answer(socket); });
            }
        });
    }

    bool listen() { return server.listen(QHostAddress::LocalHost); }

    QUrl url(const QString &path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path));
    }

private:
    static void answer(QTcpSocket *socket)
    {
        QByteArray &request = pending(socket);
        request += socket->readAll();
        if (!request.contains("\r\n\r\n"))
            return;
        const QList<QByteArray> words = request.left(request.indexOf("\r\n")).split(' ');
        const QByteArray path = words.size() > 1 ? words.at(1) : QByteArray("/");
        QByteArray status = "200 OK";
        QByteArray body = "<html><head><title>Page " + path + "</title></head><body>page " + path + "</body></html>";
        if (path == "/favicon.ico") {
            status = "404 Not Found";
            body.clear();
        }
        socket->write("HTTP/1.1 " + status + "\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: "
                      + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        socket->disconnectFromHost();
        request.clear();
    }

    static QByteArray &pending(QTcpSocket *socket)
    {
        static QHash<QTcpSocket *, QByteArray> requests;
        return requests[socket];
    }

    QTcpServer server;
};

// A 16 by 16 red PNG as a data: address, for a page's icon.
QByteArray redIconAddress()
{
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::red);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return "data:image/png;base64," + png.toBase64();
}

QAction *action(QWidget &view, const char *name)
{
    return view.findChild<QAction *>(QString::fromLatin1(name));
}

} // namespace

// The first x of a line edit whose nearest gap between characters is at
// position, which is about the middle of the character before it.
int firstXAt(QLineEdit &field, int position)
{
    for (int x = 0; x < field.width(); ++x) {
        if (field.cursorPositionAt(QPoint(x, field.height() / 2)) >= position)
            return x;
    }
    return -1;
}

void sendMouse(QLineEdit &field, QEvent::Type type, int x)
{
    const QPointF pos(x, field.height() / 2);
    const bool move = type == QEvent::MouseMove;
    QMouseEvent event(type, pos, field.mapToGlobal(pos), move ? Qt::NoButton : Qt::LeftButton,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&field, &event);
}

class TestWebView : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    QTemporaryDir dir;
    PageServer server;

    QUrl file(const QString &name, const QByteArray &content)
    {
        const QString path = dir.filePath(name);
        if (!writeFile(path, content))
            return {};
        return QUrl::fromLocalFile(path);
    }

    // Loads the view and waits for its load to end.
    static bool loadView(WebView &view)
    {
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        return finished.wait(10000) && finished.size() == 1;
    }

    // Loads url in the view's page and waits for it.
    static bool navigate(WebView &view, const QUrl &url)
    {
        if (!view.pageArea())
            return false;
        QSignalSpy finished(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        view.pageArea()->page()->load(url);
        return finished.wait(10000);
    }

    static QString shownAddress(WebView &view)
    {
        auto *field = qobject_cast<AddressField *>(view.addressField());
        return field ? field->address() : QString();
    }

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        QVERIFY(server.listen());
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
    }

    void cleanupTestCase() { profile.reset(); }

    void typedAddresses()
    {
        QCOMPARE(typedAddress(QStringLiteral("https://example.com/a?b=1#c")),
                 QUrl(QStringLiteral("https://example.com/a?b=1#c")));
        QCOMPARE(typedAddress(QStringLiteral("  http://example.com  ")), QUrl(QStringLiteral("http://example.com")));
        QCOMPARE(typedAddress(QStringLiteral("HTTPS://Example.com/")), QUrl(QStringLiteral("https://example.com/")));
        // Without a scheme, https is added.
        QCOMPARE(typedAddress(QStringLiteral("example.com/a")), QUrl(QStringLiteral("https://example.com/a")));
        QCOMPARE(typedAddress(QStringLiteral("www.qt.io")), QUrl(QStringLiteral("https://www.qt.io")));
        QCOMPARE(typedAddress(QStringLiteral("localhost:8080")), QUrl(QStringLiteral("https://localhost:8080")));
        QCOMPARE(typedAddress(QStringLiteral("intranet:8080/a")), QUrl(QStringLiteral("https://intranet:8080/a")));
        QCOMPARE(typedAddress(QStringLiteral("example.com:8443")), QUrl(QStringLiteral("https://example.com:8443")));
        // Other schemes, single words, spaces and empty text are no address.
        QVERIFY(typedAddress(QString()).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("   ")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("intranet")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("two words.com")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("ftp://example.com/file")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("file:///tmp/a.html")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("javascript:alert(1)")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("mailto:someone@example.com")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("about:blank")).isEmpty());
        QVERIFY(typedAddress(QStringLiteral("https://")).isEmpty());
    }

    void sameAddresses()
    {
        const auto same = [](const char *a, const char *b) {
            return sameAddress(QUrl(QString::fromLatin1(a)), QUrl(QString::fromLatin1(b)));
        };
        QVERIFY(same("https://example.com/a", "https://example.com/a"));
        // Fragments do not count.
        QVERIFY(same("https://example.com/a#top", "https://example.com/a"));
        QVERIFY(same("https://example.com/a#x", "https://example.com/a#y"));
        // Chromium adds "/" to an empty path and drops the default port.
        QVERIFY(same("https://example.com", "https://example.com/"));
        QVERIFY(same("https://example.com:443/a", "https://example.com/a"));
        QVERIFY(same("http://example.com:80/", "http://example.com"));
        QVERIFY(same("https://Example.COM/a", "https://example.com/a"));
        QVERIFY(!same("https://example.com/a", "https://example.com/b"));
        QVERIFY(!same("https://example.com/a?x=1", "https://example.com/a?x=2"));
        QVERIFY(!same("http://example.com/a", "https://example.com/a"));
        QVERIFY(!same("https://example.com:8443/", "https://example.com/"));
        QVERIFY(same("", ""));
    }

    void startsUnloaded()
    {
        const QUrl saved = file(QStringLiteral("start.html"), "<html><body>start</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(view.isHeavy());
        QVERIFY(!view.isLoaded());
        QCOMPARE(view.pageArea(), nullptr);
        QVERIFY(view.toolbar());
        QCOMPARE(view.toolbar()->parent(), nullptr);
        // An unloaded view shows its saved address.
        QCOMPARE(view.currentUrl(), saved);
        QCOMPARE(shownAddress(view), saved.toDisplayString());
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());
        QCOMPARE(view.zoom(), 1.0);
    }

    void loadAndUnloadKeepTheCurrentAddress()
    {
        const QUrl first = file(QStringLiteral("first.html"), "<html><head><title>First</title></head></html>");
        const QUrl second = file(QStringLiteral("second.html"), "<html><head><title>Second</title></head></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), first.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QSignalSpy loaded(&view, &ItemView::loadedChanged);

        QVERIFY(loadView(view));
        QVERIFY(view.isLoaded());
        QVERIFY(view.pageArea());
        QCOMPARE(view.pageArea()->page()->profile(), profile.get());
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), true);
        QCOMPARE(view.currentUrl(), first);

        QVERIFY(navigate(view, second));
        QCOMPARE(view.currentUrl(), second);
        QCOMPARE(shownAddress(view), second.toDisplayString());

        // Unloading drops the page and keeps where it was.
        view.unload();
        QVERIFY(!view.isLoaded());
        QCOMPARE(view.pageArea(), nullptr);
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(loaded.at(1).at(0).toBool(), false);
        QCOMPARE(view.currentUrl(), second);
        // A second unload does nothing.
        view.unload();
        QCOMPARE(loaded.size(), 2);

        // Loading again goes back there, not to the saved address.
        QVERIFY(loadView(view));
        QCOMPARE(view.currentUrl(), second);
        QCOMPARE(view.pageArea()->page()->title(), QStringLiteral("Second"));
        QCOMPARE(context.stored.value(QStringLiteral("url")).toString(), first.toString());
    }

    void unloadWhileLoadingEndsTheLoad()
    {
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), server.url(QStringLiteral("/slow")).toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        view.unload();
        QCOMPARE(finished.size(), 1);
        QTest::qWait(100);
        QCOMPARE(finished.size(), 1);
    }

    // While a page loads, the busy bar runs and the Reload icon turns; a
    // click on Reload then stops the load. Both end with the load, and with
    // an unload in the middle of one.
    void busyWhileLoading()
    {
        const QUrl saved = file(QStringLiteral("busy.html"), "<html><body>busy</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        auto *bar = view.findChild<BusyBar *>(QStringLiteral("busyBar"));
        QVERIFY(bar);
        auto *reload = view.toolbar()->findChild<QToolButton *>(QStringLiteral("reloadButton"));
        QVERIFY(reload);
        auto *spinner = reload->findChild<SpinningIcon *>();
        QVERIFY(spinner);
        QVERIFY(!bar->isBusy());
        QVERIFY(!spinner->isSpinning());

        // The view's own handler runs before the test's, so the test sees
        // the state the view left at the start of the load.
        view.load();
        bool busyAtStart = false;
        bool spinningAtStart = false;
        QString toolTipAtStart;
        connect(view.pageArea()->page(), &QWebEnginePage::loadingChanged, this,
                [&](const QWebEngineLoadingInfo &info) {
                    if (info.status() != QWebEngineLoadingInfo::LoadStartedStatus)
                        return;
                    busyAtStart = bar->isBusy();
                    spinningAtStart = spinner->isSpinning();
                    toolTipAtStart = reload->toolTip();
                });
        QSignalSpy finished(&view, &ItemView::loadFinished);
        QVERIFY(finished.wait(10000));
        QVERIFY(busyAtStart);
        QVERIFY(spinningAtStart);
        QCOMPARE(toolTipAtStart, QStringLiteral("Stop"));
        QVERIFY(!bar->isBusy());
        QVERIFY(!spinner->isSpinning());
        QCOMPARE(reload->toolTip(), QStringLiteral("Reload"));

        // A server that never answers keeps the page loading; unloading in
        // the middle stops both.
        QTcpServer silent;
        QVERIFY(silent.listen(QHostAddress::LocalHost));
        view.unload();
        context.stored.insert(QStringLiteral("url"),
                              QStringLiteral("http://127.0.0.1:%1/").arg(silent.serverPort()));
        view.backToSaved();
        view.load();
        QTRY_VERIFY_WITH_TIMEOUT(bar->isBusy(), 10000);
        QVERIFY(spinner->isSpinning());
        view.unload();
        QVERIFY(!bar->isBusy());
        QVERIFY(!spinner->isSpinning());
    }

    // The view pool with a limit of 0 unloads a hidden view as soon as it
    // reports that it loaded, inside load(). load() must not use the page
    // after that, and the load still ends once.
    void unloadedByThePoolInsideLoad()
    {
        const QUrl saved = file(QStringLiteral("pooled.html"), "<html><body>pooled</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        ViewPool pool;
        pool.setLimit(0);
        connect(&view, &ItemView::loadedChanged, &pool, [&pool, &view](bool loaded) {
            if (!loaded) {
                pool.remove(&view);
                return;
            }
            pool.add(&view, [&view] { view.unload(); });
            pool.setVisible(&view, false);
        });
        QSignalSpy finished(&view, &ItemView::loadFinished);
        QSignalSpy loaded(&view, &ItemView::loadedChanged);

        view.load();
        QVERIFY(!view.isLoaded());
        QCOMPARE(view.pageArea(), nullptr);
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(view.currentUrl(), saved);
        QTest::qWait(100);
        QCOMPARE(finished.size(), 1);
    }

    // The same for a temporary tab that a page's request opens in the
    // background.
    void unloadedInsideOpenRequest()
    {
        const QUrl target = file(QStringLiteral("bg-target.html"), "<html><head><title>Target</title></head></html>");
        const QUrl opener = file(QStringLiteral("bg-opener.html"),
                                 "<html><body><a id=\"link\" href=\"bg-target.html\" target=\"_blank\">open</a>"
                                 "</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), opener.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));

        FakeItemContext temporaryContext(QJsonObject{}, QString());
        temporaryContext.webProfile = profile.get();
        WebView temporary(temporaryContext);
        connect(&temporary, &ItemView::loadedChanged, this, [&temporary](bool loaded) {
            if (loaded)
                temporary.unload();
        });
        bool opened = false;
        context.onNewWindow = [&temporary, &opened](QWebEngineNewWindowRequest &request) {
            opened = temporary.openRequest(request);
        };

        view.pageArea()->page()->runJavaScript(QStringLiteral("document.getElementById('link').click();"));
        QTRY_COMPARE_WITH_TIMEOUT(context.newWindows, 1, 10000);
        QVERIFY(opened);
        QVERIFY(!temporary.isLoaded());
        QCOMPARE(temporary.pageArea(), nullptr);
    }

    // load() while a load runs adds nothing: its loadFinished() comes once.
    void loadWhileLoadingEndsOnce()
    {
        const QUrl saved = file(QStringLiteral("twice.html"), "<html><body>twice</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        view.load();
        QVERIFY(finished.wait(10000));
        QTest::qWait(200);
        QCOMPARE(finished.size(), 1);

        // Loaded and idle, load() ends at once, once.
        view.load();
        QVERIFY(finished.wait(10000));
        QTest::qWait(100);
        QCOMPARE(finished.size(), 2);
    }

    // Text typed in the address field stays while its context menu is open,
    // and goes when the focus leaves for anything else.
    void typedTextStaysWhileAPopupIsOpen()
    {
        AddressField field;
        field.setAddress(QStringLiteral("https://example.com/"));
        field.setText(QStringLiteral("example.org"));
        field.setModified(true);

        QFocusEvent popup(QEvent::FocusOut, Qt::PopupFocusReason);
        QCoreApplication::sendEvent(&field, &popup);
        QCOMPARE(field.text(), QStringLiteral("example.org"));
        QVERIFY(field.isModified());

        QFocusEvent away(QEvent::FocusOut, Qt::MouseFocusReason);
        QCoreApplication::sendEvent(&field, &away);
        QVERIFY(field.text() != QStringLiteral("example.org"));
        QVERIFY(!field.isModified());
    }

    // A double-click selects the word clicked, and the small moves before
    // the release do not cut it. A longer move adds whole words.
    void doubleClickSelectsWholeWords()
    {
        const QString text = QStringLiteral("https://example.com/central-helmcharts/-/requests/713");
        const QString word = QStringLiteral("helmcharts");
        const int start = int(text.indexOf(word));
        const int end = start + int(word.size());
        // A slow computer must not end the wait for a triple click early.
        const int interval = QApplication::doubleClickInterval();
        const auto restore = qScopeGuard([interval] { QApplication::setDoubleClickInterval(interval); });
        QApplication::setDoubleClickInterval(60000);
        WordLineEdit field;
        field.resize(900, field.sizeHint().height());
        field.setText(text);
        field.show();

        const auto doubleClick = [&](int x) {
            sendMouse(field, QEvent::MouseButtonPress, x);
            sendMouse(field, QEvent::MouseButtonRelease, x);
            sendMouse(field, QEvent::MouseButtonDblClick, x);
        };

        const int middle = firstXAt(field, start + 6);
        QVERIFY(middle > 0);
        doubleClick(middle);
        QCOMPARE(field.selectedText(), word);
        for (const int x : {middle + 1, middle - 1, middle + 20, middle - 20}) {
            sendMouse(field, QEvent::MouseMove, x);
            QCOMPARE(field.selectedText(), word);
        }

        // On to "requests", back to "central", and back to the word.
        sendMouse(field, QEvent::MouseMove, firstXAt(field, int(text.indexOf(QStringLiteral("requests"))) + 3));
        QCOMPARE(field.selectedText(), QStringLiteral("helmcharts/-/requests"));
        sendMouse(field, QEvent::MouseMove, firstXAt(field, int(text.indexOf(QStringLiteral("central"))) + 3));
        QCOMPARE(field.selectedText(), QStringLiteral("central-helmcharts"));
        sendMouse(field, QEvent::MouseMove, middle);
        QCOMPARE(field.selectedText(), word);
        sendMouse(field, QEvent::MouseButtonRelease, middle);
        QCOMPARE(field.selectedText(), word);

        // The halves of the word's first and last characters count as the
        // word too.
        doubleClick(firstXAt(field, end) + 1);
        QCOMPARE(field.selectedText(), word);
        sendMouse(field, QEvent::MouseButtonRelease, middle);
        doubleClick(firstXAt(field, start + 1) - 1);
        QCOMPARE(field.selectedText(), word);

        // The third press selects everything, and a small move keeps it.
        const int x = firstXAt(field, start + 1) - 1;
        sendMouse(field, QEvent::MouseButtonRelease, x);
        sendMouse(field, QEvent::MouseButtonPress, x);
        QCOMPARE(field.selectedText(), text);
        sendMouse(field, QEvent::MouseMove, x + 1);
        QCOMPARE(field.selectedText(), text);
        sendMouse(field, QEvent::MouseButtonRelease, x + 1);

        // A press and a move still select by characters. The field is a new
        // one, as the first still waits for a triple click.
        WordLineEdit plain;
        plain.resize(field.size());
        plain.setText(text);
        plain.show();
        sendMouse(plain, QEvent::MouseButtonPress, firstXAt(plain, start));
        sendMouse(plain, QEvent::MouseMove, firstXAt(plain, start + 4));
        sendMouse(plain, QEvent::MouseButtonRelease, firstXAt(plain, start + 4));
        QCOMPARE(plain.selectedText(), QStringLiteral("helm"));

        // An empty field has no word.
        field.clear();
        doubleClick(5);
        sendMouse(field, QEvent::MouseMove, 8);
        QVERIFY(!field.hasSelectedText());
    }

    // Copy Address copies the current address, percent-encoded, not a text
    // typed and not entered. Without an address it is disabled.
    void copyAddress()
    {
        const QUrl saved(QStringLiteral("https://example.com/a%20b?q=%C3%A9#c"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString(QUrl::FullyEncoded)}});
        WebView view(context);
        auto *button = view.toolbar()->findChild<QAbstractButton *>(QStringLiteral("copyAddressButton"));
        QVERIFY(button);
        QVERIFY(button->isEnabled());
        view.addressField()->setText(QStringLiteral("example.org"));
        QGuiApplication::clipboard()->setText(QStringLiteral("before"));
        button->click();
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("https://example.com/a%20b?q=%C3%A9#c"));

        FakeItemContext blank(QJsonObject{});
        WebView blankView(blank);
        button = blankView.toolbar()->findChild<QAbstractButton *>(QStringLiteral("copyAddressButton"));
        QVERIFY(button);
        QVERIFY(!button->isEnabled());
    }

    void itemWithoutAddressLoadsNothing()
    {
        FakeItemContext context;
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(view.currentUrl().isEmpty());
        QVERIFY(loadView(view));
        QVERIFY(view.isLoaded());
        QVERIFY(view.currentUrl().isEmpty());
        QVERIFY(context.updates.isEmpty());
    }

    // The tab menu's Back to Saved, on one tab or several: a loaded page
    // loads its saved address; an unloaded one loads it when shown, not now.
    void backToSavedFromTheMenu()
    {
        const QUrl a = server.url(QStringLiteral("/a"));
        const QUrl b = server.url(QStringLiteral("/b"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), a.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(!view.isAwayFromSaved());
        QVERIFY(loadView(view));
        QVERIFY(navigate(view, b));
        QVERIFY(view.isAwayFromSaved());
        QSignalSpy pageLoaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        view.backToSaved();
        QVERIFY(pageLoaded.wait(10000));
        QCOMPARE(view.currentUrl(), a);
        QVERIFY(!view.isAwayFromSaved());
        QVERIFY(context.updates.isEmpty());

        QVERIFY(navigate(view, b));
        view.unload();
        QVERIFY(view.isAwayFromSaved());
        view.backToSaved();
        QVERIFY(!view.isLoaded());
        QVERIFY(!view.isAwayFromSaved());
        QCOMPARE(view.currentUrl(), a);
    }

    void savedAddressButtons()
    {
        const QUrl a = server.url(QStringLiteral("/a"));
        const QUrl b = server.url(QStringLiteral("/b"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), a.toString()}, {QStringLiteral("zoom"), 1.25}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QCOMPARE(view.pageArea()->page()->title(), QStringLiteral("Page /a"));
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());

        // Only the fragment differs: the same address.
        const QUrl withFragment = server.url(QStringLiteral("/a#part"));
        view.pageArea()->page()->load(withFragment);
        QTRY_COMPARE_WITH_TIMEOUT(view.currentUrl(), withFragment, 10000);
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());

        QVERIFY(navigate(view, b));
        QVERIFY(!view.savePageButton()->isHidden());
        QVERIFY(!view.backToSavedButton()->isHidden());

        // Back to saved loads the saved address and changes nothing.
        QSignalSpy pageLoaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        view.backToSavedButton()->click();
        QVERIFY(pageLoaded.wait(10000));
        QCOMPARE(view.currentUrl(), a);
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());
        QVERIFY(context.updates.isEmpty());

        // Save this page asks first; declining changes nothing.
        QVERIFY(navigate(view, b));
        QList<QUrl> asked;
        bool accept = false;
        view.setSaveConfirm([&](const QUrl &address) {
            asked.append(address);
            return accept;
        });
        view.savePageButton()->click();
        QCOMPARE(asked, QList<QUrl>{b});
        QVERIFY(context.updates.isEmpty());
        QVERIFY(!view.savePageButton()->isHidden());

        // Accepting replaces the url and keeps the other keys.
        accept = true;
        view.savePageButton()->click();
        QCOMPARE(asked.size(), 2);
        QCOMPARE(context.updates.size(), 1);
        QCOMPARE(context.stored,
                 (QJsonObject{{QStringLiteral("url"), b.toString()}, {QStringLiteral("zoom"), 1.25}}));
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());

        // A new saved address from elsewhere changes the buttons, not the
        // page.
        context.stored.insert(QStringLiteral("url"), a.toString());
        view.configChanged();
        QCOMPARE(view.currentUrl(), b);
        QVERIFY(!view.savePageButton()->isHidden());
        QVERIFY(!view.backToSavedButton()->isHidden());
    }

    // A page that cannot be saved, such as a local file, can still go back.
    void localFileCanOnlyGoBack()
    {
        const QUrl saved = server.url(QStringLiteral("/home"));
        const QUrl local = file(QStringLiteral("local.html"), "<html><body>local</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QVERIFY(navigate(view, local));
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(!view.backToSavedButton()->isHidden());
    }

    void temporaryTabHasNoSavedAddressButtons()
    {
        const QUrl a = server.url(QStringLiteral("/a"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), a.toString()}}, QString());
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QVERIFY(navigate(view, server.url(QStringLiteral("/b"))));
        QVERIFY(view.savePageButton()->isHidden());
        QVERIFY(view.backToSavedButton()->isHidden());
        QVERIFY(context.updates.isEmpty());
        // A temporary tab's title still reaches its context.
        QCOMPARE(context.titles.last(), QStringLiteral("Page /b"));
    }

    // An item without an address takes the first page loaded in it, here
    // typed in the address field (decision 0026).
    void firstAddressOfABlankItem()
    {
        FakeItemContext context;
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));

        const QUrl a = server.url(QStringLiteral("/a"));
        QSignalSpy pageLoaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        view.addressField()->setText(a.toString());
        QTest::keyClick(view.addressField(), Qt::Key_Return);
        QVERIFY(pageLoaded.wait(10000));
        QCOMPARE(context.updates.size(), 1);
        QCOMPARE(context.stored, (QJsonObject{{QStringLiteral("url"), a.toString()}}));
        QVERIFY(view.savePageButton()->isHidden());

        // Later pages do not change it.
        QVERIFY(navigate(view, server.url(QStringLiteral("/b"))));
        QCOMPARE(context.updates.size(), 1);
        QVERIFY(!view.backToSavedButton()->isHidden());
    }

    // Typed text that is no address loads nothing.
    void typedTextThatIsNoAddress()
    {
        FakeItemContext context;
        context.webProfile = profile.get();
        WebView view(context);
        view.addressField()->setText(QStringLiteral("not an address"));
        QTest::keyClick(view.addressField(), Qt::Key_Return);
        QVERIFY(!view.isLoaded());
    }

    void blankFileIsNotTaken()
    {
        const QUrl local = file(QStringLiteral("blank.html"), "<html><body>blank</body></html>");
        FakeItemContext context;
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QVERIFY(navigate(view, local));
        QVERIFY(context.updates.isEmpty());
    }

    void zoomIsSaved()
    {
        const QUrl page = file(QStringLiteral("zoom.html"), "<html><body>zoom</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QAction *zoomIn = action(view, "zoomInAction");
        QAction *zoomOut = action(view, "zoomOutAction");
        QAction *zoomReset = action(view, "zoomResetAction");
        QVERIFY(zoomIn && zoomOut && zoomReset);
        QVERIFY(zoomIn->shortcuts().contains(QKeySequence(QKeySequence::ZoomIn)));
        QCOMPARE(zoomReset->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_0));
        QCOMPARE(zoomIn->shortcutContext(), Qt::WidgetWithChildrenShortcut);
        // The toolbar has the shortcuts too.
        QVERIFY(view.toolbar()->actions().contains(zoomIn));

        zoomIn->trigger();
        QCOMPARE(view.zoom(), 1.1);
        QCOMPARE(context.stored.value(QStringLiteral("zoom")).toDouble(), 1.1);
        zoomIn->trigger();
        QCOMPARE(view.zoom(), 1.25);

        // The page takes the zoom when it loads.
        QVERIFY(loadView(view));
        QCOMPARE(view.pageArea()->page()->zoomFactor(), 1.25);

        zoomOut->trigger();
        zoomOut->trigger();
        zoomOut->trigger();
        QCOMPARE(view.zoom(), 0.9);
        QCOMPARE(view.pageArea()->page()->zoomFactor(), 0.9);

        // Back to 1, the key goes.
        zoomReset->trigger();
        QCOMPARE(view.zoom(), 1.0);
        QVERIFY(!context.stored.contains(QStringLiteral("zoom")));
        QCOMPARE(context.stored.value(QStringLiteral("url")).toString(), page.toString());

        // Chrome's limits.
        for (int i = 0; i < 20; ++i)
            zoomIn->trigger();
        QCOMPARE(view.zoom(), 5.0);
        for (int i = 0; i < 20; ++i)
            zoomOut->trigger();
        QCOMPARE(view.zoom(), 0.25);

        // A zoom from elsewhere applies.
        context.stored.insert(QStringLiteral("zoom"), 1.5);
        const qsizetype updates = context.updates.size();
        view.configChanged();
        QCOMPARE(view.zoom(), 1.5);
        QCOMPARE(view.pageArea()->page()->zoomFactor(), 1.5);
        QCOMPARE(context.updates.size(), updates);
    }

    void zoomFromConfig()
    {
        FakeItemContext context(QJsonObject{{QStringLiteral("zoom"), 2.0}});
        WebView view(context);
        QCOMPARE(view.zoom(), 2.0);
        FakeItemContext wrong(QJsonObject{{QStringLiteral("zoom"), QStringLiteral("big")}});
        WebView other(wrong);
        QCOMPARE(other.zoom(), 1.0);
    }

    void desktopVersionByDefault()
    {
        const QUrl page = file(QStringLiteral("desktop.html"), "<html><body>desktop</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(!view.isMobile());
        QVERIFY(loadView(view));
        QVERIFY(!view.pageArea()->page()->isMobile());
        QCOMPARE(view.pageArea()->columnWidth(), 0);
    }

    // The page is in mobile version before its first load, in a column that
    // grows with the zoom.
    void mobileVersionFromConfig()
    {
        const QUrl page = file(QStringLiteral("mobile.html"), "<html><body>mobile</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()},
                                            {QStringLiteral("zoom"), 1.5},
                                            {QStringLiteral("mobile"), true}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(view.isMobile());
        QVERIFY(loadView(view));
        QVERIFY(view.pageArea()->page()->isMobile());
        QCOMPARE(view.pageArea()->columnWidth(), mobileColumnWidth(1.5));

        QString userAgent;
        bool done = false;
        view.pageArea()->page()->runJavaScript(QStringLiteral("navigator.userAgent"), [&](const QVariant &value) {
            userAgent = value.toString();
            done = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
        QCOMPARE(userAgent, mobileUserAgent());

        QAction *zoomReset = action(view, "zoomResetAction");
        QVERIFY(zoomReset);
        zoomReset->trigger();
        QCOMPARE(view.pageArea()->columnWidth(), kMobileWidth);
        // The view never writes the key itself.
        QVERIFY(context.stored.value(QStringLiteral("mobile")).toBool());
    }

    void mobileVersionChangeReloadsAPage()
    {
        const QUrl page = file(QStringLiteral("switch.html"), "<html><body>switch</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QSignalSpy loaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);

        context.stored.insert(QStringLiteral("mobile"), true);
        view.configChanged();
        QVERIFY(view.isMobile());
        QVERIFY(view.pageArea()->page()->isMobile());
        QCOMPARE(view.pageArea()->columnWidth(), kMobileWidth);
        QVERIFY(loaded.wait(10000));
        QCOMPARE(view.pageArea()->page()->url(), page);

        loaded.clear();
        context.stored.remove(QStringLiteral("mobile"));
        view.configChanged();
        QVERIFY(!view.isMobile());
        QVERIFY(!view.pageArea()->page()->isMobile());
        QCOMPARE(view.pageArea()->columnWidth(), 0);
        QVERIFY(loaded.wait(10000));

        // The same value again does not reload.
        loaded.clear();
        view.configChanged();
        QVERIFY(!loaded.wait(300));
    }

    // config.refresh reloads a loaded page every so many seconds; an
    // unloaded page waits, and turning it off stops the wait.
    void autoRefreshReloadsALoadedPage()
    {
        const QUrl page = file(QStringLiteral("refresh.html"), "<html><body>refresh</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()},
                                            {QStringLiteral("refresh"), 1}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(!view.isAutoRefreshPending());
        QVERIFY(loadView(view));
        QTRY_VERIFY(view.isAutoRefreshPending());
        QSignalSpy loaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        QVERIFY(loaded.wait(5000));
        QCOMPARE(view.pageArea()->page()->url(), page);
        QTRY_VERIFY(view.isAutoRefreshPending());

        view.unload();
        QVERIFY(!view.isAutoRefreshPending());
        QTest::qWait(1500);
        QVERIFY(!view.isLoaded());

        QVERIFY(loadView(view));
        QTRY_VERIFY(view.isAutoRefreshPending());
        context.stored.remove(QStringLiteral("refresh"));
        view.configChanged();
        QVERIFY(!view.isAutoRefreshPending());
        QSignalSpy none(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        QVERIFY(!none.wait(1500));
        // The view never writes the key itself.
        QVERIFY(!context.stored.contains(QStringLiteral("refresh")));
    }

    void mobileVersionChangeOnAnUnloadedView()
    {
        const QUrl page = file(QStringLiteral("unloaded.html"), "<html><body>unloaded</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        context.stored.insert(QStringLiteral("mobile"), true);
        view.configChanged();
        QVERIFY(view.isMobile());
        QVERIFY(!view.isLoaded());
        QVERIFY(loadView(view));
        QVERIFY(view.pageArea()->page()->isMobile());
        QCOMPARE(view.pageArea()->columnWidth(), kMobileWidth);
    }

    // config.newerChrome makes the page report the estimated Chrome version
    // before its first load; a change reloads the page.
    void newerChromeFromConfigAndChange()
    {
        const QUrl page = file(QStringLiteral("newer.html"), "<html><body>newer</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()},
                                            {QStringLiteral("newerChrome"), true}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(view.reportsNewerChrome());
        QVERIFY(loadView(view));
        const int expected = estimatedStableChromeMajor(QDate::currentDate());
        QVERIFY(expected > engineChromeMajor());
        QCOMPARE(view.pageArea()->page()->chromeMajor(), expected);
        QVERIFY(!view.pageArea()->page()->isMobile());

        QString userAgent;
        bool done = false;
        view.pageArea()->page()->runJavaScript(QStringLiteral("navigator.userAgent"), [&](const QVariant &value) {
            userAgent = value.toString();
            done = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
        QVERIFY2(userAgent.contains(QStringLiteral("Chrome/%1.0.0.0").arg(expected)), qPrintable(userAgent));

        QSignalSpy loaded(view.pageArea()->page(), &QWebEnginePage::loadFinished);
        context.stored.remove(QStringLiteral("newerChrome"));
        view.configChanged();
        QVERIFY(!view.reportsNewerChrome());
        QCOMPARE(view.pageArea()->page()->chromeMajor(), 0);
        QVERIFY(loaded.wait(10000));
        // The view never writes the key itself.
        QVERIFY(!context.stored.contains(QStringLiteral("newerChrome")));
    }

    void titleAndIconReachTheContext()
    {
        const QUrl page = file(QStringLiteral("titled.html"),
                               "<html><head><title>Hello</title><link rel=\"icon\" href=\"" + redIconAddress()
                                   + "\"></head><body>hello</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));
        QCOMPARE(context.titles, QStringList{QStringLiteral("Hello")});
        QTRY_VERIFY_WITH_TIMEOUT(!context.icons.isEmpty(), 10000);
        QVERIFY(!context.icons.last().isNull());
    }

    // A link that opens a new tab reaches the context, which opens it in a
    // temporary tab's view with openRequest().
    void newWindowRequestReachesTheContext()
    {
        const QUrl target = file(QStringLiteral("target.html"), "<html><head><title>Target</title></head></html>");
        const QUrl opener = file(QStringLiteral("opener.html"),
                                 "<html><body><a id=\"link\" href=\"target.html\" target=\"_blank\">open</a>"
                                 "</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), opener.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));

        FakeItemContext temporaryContext(QJsonObject{}, QString());
        temporaryContext.webProfile = profile.get();
        WebView temporary(temporaryContext);
        QSignalSpy temporaryLoaded(&temporary, &ItemView::loadedChanged);
        context.onNewWindow = [&temporary](QWebEngineNewWindowRequest &request) {
            QVERIFY(temporary.openRequest(request));
        };

        view.pageArea()->page()->runJavaScript(QStringLiteral("document.getElementById('link').click();"));
        QTRY_COMPARE_WITH_TIMEOUT(context.newWindows, 1, 10000);
        QVERIFY(temporary.isLoaded());
        QCOMPARE(temporaryLoaded.size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(temporary.currentUrl(), target, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(temporaryContext.titles.value(0), QStringLiteral("Target"), 10000);
    }

    // A link opened in a new window, here by Shift+click, goes to the
    // browser, not to a temporary tab.
    void newWindowOpensInTheBrowser()
    {
        const QUrl opener = file(QStringLiteral("shift.html"),
                                 "<html><body><a id=\"link\" href=\"target.html\">open</a></body></html>");
        const QUrl target = opener.resolved(QUrl(QStringLiteral("target.html")));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), opener.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QVERIFY(loadView(view));

        view.pageArea()->page()->runJavaScript(QStringLiteral(
            "document.getElementById('link').dispatchEvent("
            "new MouseEvent('click', {bubbles: true, cancelable: true, shiftKey: true}));"));
        QTRY_COMPARE_WITH_TIMEOUT(context.browserOpens.size(), 1, 10000);
        QCOMPARE(context.browserOpens.at(0), QList<QUrl>{target});
        QCOMPARE(context.newWindows, 0);
    }

    // Chromium's menu, as adaptPageMenu() changes it.
    void pageMenu()
    {
        QMenu menu;
        QAction *newTab = menu.addAction(QStringLiteral("Open link in new tab"));
        QAction newWindow(QStringLiteral("Open link in new window"));
        menu.addAction(&newWindow);
        QAction *copy = menu.addAction(QStringLiteral("Copy link address"));
        const QUrl link(QStringLiteral("https://example.com/a"));
        int added = 0;
        const std::function<void()> addLink = [&added] { ++added; };

        // On a link: renamed, and Add Link to Tab Group right after it.
        QAction *add = adaptPageMenu(&menu, &newWindow, link, addLink);
        QVERIFY(add);
        QCOMPARE(newWindow.text(), QStringLiteral("Open Link in Browser"));
        QCOMPARE(add->text(), QStringLiteral("Add Link to Tab Group"));
        QCOMPARE(menu.actions(), (QList<QAction *>{newTab, &newWindow, add, copy}));
        add->trigger();
        QCOMPARE(added, 1);

        // As the last action, it goes at the end.
        QMenu last;
        last.addAction(&newWindow);
        QAction *atEnd = adaptPageMenu(&last, &newWindow, link, addLink);
        QCOMPARE(last.actions(), (QList<QAction *>{&newWindow, atEnd}));

        // Not where links are not added, not for an address that is no web
        // page, and not in a menu without the link's actions.
        QMenu other;
        other.addAction(&newWindow);
        QVERIFY(!adaptPageMenu(&other, &newWindow, link, {}));
        QVERIFY(!adaptPageMenu(&other, &newWindow, QUrl(QStringLiteral("mailto:a@example.com")), addLink));
        QVERIFY(!adaptPageMenu(&other, &newWindow, QUrl(), addLink));
        QCOMPARE(other.actions().size(), 1);
        QMenu noLink;
        noLink.addAction(QStringLiteral("Back"));
        QVERIFY(!adaptPageMenu(&noLink, &newWindow, link, addLink));
        QCOMPARE(noLink.actions().size(), 1);
        QVERIFY(!adaptPageMenu(&noLink, nullptr, link, addLink));
    }

    void openInBrowser()
    {
        const QUrl a = server.url(QStringLiteral("/a"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), a.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        QAction *open = action(view, "openInBrowserAction");
        QVERIFY(open);
        QCOMPARE(open->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));

        // Unloaded, the saved address opens.
        open->trigger();
        QCOMPARE(context.browserOpens, (QList<QList<QUrl>>{{a}}));

        QVERIFY(loadView(view));
        const QUrl b = server.url(QStringLiteral("/b"));
        QVERIFY(navigate(view, b));
        auto *button = view.toolbar()->findChild<QAbstractButton *>(QStringLiteral("browserButton"));
        QVERIFY(button);
        button->click();
        QCOMPARE(context.browserOpens.size(), 2);
        QCOMPARE(context.browserOpens.last(), QList<QUrl>{b});
    }

    // An item that opens only in the browser shows its host, a button that
    // opens the saved address, and the address in a read-only toolbar. It
    // holds no page and is light.
    void browserOnlyView()
    {
        const QUrl saved(QStringLiteral("https://www.console.example.com/home?project=a"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), saved.toString()},
                                            {QStringLiteral("browserOnly"), true}});
        BrowserOnlyView view(context);
        QVERIFY(!view.isHeavy());
        QVERIFY(view.isLoaded());
        QVERIFY(!view.findChild<PageArea *>());
        QCOMPARE(view.currentUrl(), saved);
        QCOMPARE(view.hostLabel()->text(), QStringLiteral("console.example.com"));
        QVERIFY(view.addressField()->isReadOnly());
        QCOMPARE(view.addressField()->text(), saved.toDisplayString());

        view.openButton()->click();
        QCOMPARE(context.browserOpens, (QList<QList<QUrl>>{{saved}}));
        auto *button = view.toolbar()->findChild<QAbstractButton *>(QStringLiteral("browserButton"));
        QVERIFY(button);
        button->click();
        QAction *open = action(view, "openInBrowserAction");
        QVERIFY(open);
        QCOMPARE(open->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
        open->trigger();
        QCOMPARE(context.browserOpens.size(), 3);
        QCOMPARE(context.browserOpens.last(), QList<QUrl>{saved});

        auto *copy = view.toolbar()->findChild<QAbstractButton *>(QStringLiteral("copyAddressButton"));
        QVERIFY(copy);
        copy->click();
        QCOMPARE(QGuiApplication::clipboard()->text(), saved.toString());

        // Open in Chrome shows only while the extension is connected, checked
        // each time the view shows.
        view.show();
        QVERIFY(!view.chromeButton()->isVisible());
        view.hide();
        context.chromeAvailable = true;
        view.show();
        QVERIFY(view.chromeButton()->isVisible());
        view.chromeButton()->click();
        QCOMPARE(context.chromeOpens, (QList<QList<QUrl>>{{saved}}));
        QCOMPARE(context.browserOpens.size(), 3);
        view.hide();

        // A new saved address shows at once.
        const QUrl other(QStringLiteral("https://other.example/"));
        context.stored.insert(QStringLiteral("url"), other.toString());
        view.configChanged();
        QCOMPARE(view.hostLabel()->text(), QStringLiteral("other.example"));
        QCOMPARE(view.currentUrl(), other);

        // Without an address there is nothing to open.
        context.stored.remove(QStringLiteral("url"));
        view.configChanged();
        QVERIFY(!view.openButton()->isEnabled());
        QVERIFY(!button->isEnabled());
        open->trigger();
        QCOMPARE(context.browserOpens.size(), 3);
    }

    void findBar()
    {
        const QUrl page = file(QStringLiteral("find.html"), "<html><body>apple banana apple</body></html>");
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), page.toString()}});
        context.webProfile = profile.get();
        WebView view(context);
        // Chromium finds only in a page that is laid out.
        view.resize(400, 300);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(loadView(view));

        auto *bar = view.findChild<QWidget *>(QStringLiteral("findBar"));
        auto *field = view.findChild<QLineEdit *>(QStringLiteral("findField"));
        auto *count = view.findChild<QLabel *>(QStringLiteral("findCount"));
        QVERIFY(bar && field && count);
        QVERIFY(bar->isHidden());

        QAction *find = action(view, "findAction");
        QVERIFY(find);
        QCOMPARE(find->shortcut(), QKeySequence(QKeySequence::Find));
        find->trigger();
        QVERIFY(!bar->isHidden());

        field->setText(QStringLiteral("apple"));
        QTRY_COMPARE_WITH_TIMEOUT(count->text(), QStringLiteral("1 of 2"), 10000);
        QTest::keyClick(field, Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(count->text(), QStringLiteral("2 of 2"), 10000);
        QTest::keyClick(field, Qt::Key_Return, Qt::ShiftModifier);
        QTRY_COMPARE_WITH_TIMEOUT(count->text(), QStringLiteral("1 of 2"), 10000);

        field->setText(QStringLiteral("cherry"));
        QTRY_COMPARE_WITH_TIMEOUT(count->text(), QStringLiteral("No matches"), 10000);

        QTest::keyClick(field, Qt::Key_Escape);
        QVERIFY(bar->isHidden());
        QVERIFY(count->text().isEmpty());
    }

    void escapePutsTheAddressBack()
    {
        const QUrl a = server.url(QStringLiteral("/a"));
        FakeItemContext context(QJsonObject{{QStringLiteral("url"), a.toString()}});
        WebView view(context);
        view.addressField()->setText(QStringLiteral("example.org"));
        view.addressField()->setModified(true);
        QTest::keyClick(view.addressField(), Qt::Key_Escape);
        QCOMPARE(view.addressField()->text(), a.toDisplayString());
        QVERIFY(!view.isLoaded());
    }
};

MP_WEB_TEST_MAIN(TestWebView)
#include "tst_web_view.moc"
