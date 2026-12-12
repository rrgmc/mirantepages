// Tests KindRegistry and the kinds that registerKinds() adds: their order,
// ids, names, icons and addresses, the members the item dialog uses
// (acceptsUrl, configFromUrl, newConfig, defaultTitle, usesProfile), the
// new-item choices, the mobile version, the view keys, the views that
// createView() makes, and an unknown id.
#include "kinds/ItemKind.h"
#include "kinds/KindRegistry.h"
#include "kinds/markdown/MarkdownView.h"
#include "kinds/plugin/PluginServices.h"
#include "kinds/web/BrowserOnlyView.h"
#include "kinds/web/WebView.h"

#include "../support/WebTestMain.h"
#include "FakeItemContext.h"

#include <QJsonObject>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

// A kind of a later build, for the order of add().
class FakeKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("pdf"); }
    QString name() const override { return QStringLiteral("PDF"); }
    QString iconName() const override { return QStringLiteral("unknown"); }
    QString address(const QJsonObject &config) const override
    {
        return config.value(QStringLiteral("path")).toString();
    }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return {}; }
};

} // namespace

class TestKindRegistry : public QObject {
    Q_OBJECT
private slots:
    void emptyAtFirst()
    {
        KindRegistry registry;
        QVERIFY(registry.all().empty());
        QCOMPARE(registry.find(QStringLiteral("web")), nullptr);
    }

    void webThenMarkdownThenPlugin()
    {
        KindRegistry registry;
        registerKinds(registry);
        const std::vector<const ItemKind *> kinds = registry.all();
        QCOMPARE(kinds.size(), size_t(3));
        QCOMPARE(kinds[0]->id(), QStringLiteral("web"));
        QCOMPARE(kinds[1]->id(), QStringLiteral("markdown"));
        QCOMPARE(kinds[2]->id(), QStringLiteral("plugin"));
        QCOMPARE(registry.find(QStringLiteral("web")), kinds[0]);
        QCOMPARE(registry.find(QStringLiteral("markdown")), kinds[1]);
        QCOMPARE(registry.find(QStringLiteral("plugin")), kinds[2]);
    }

    // The overload with services adds the same kinds in the same order.
    void overloadAddsPluginAfterMarkdown()
    {
        KindRegistry registry;
        registerKinds(registry, PluginServices{});
        const std::vector<const ItemKind *> kinds = registry.all();
        QCOMPARE(kinds.size(), size_t(3));
        QCOMPARE(kinds[0]->id(), QStringLiteral("web"));
        QCOMPARE(kinds[1]->id(), QStringLiteral("markdown"));
        QCOMPARE(kinds[2]->id(), QStringLiteral("plugin"));
    }

    // Web page and Markdown keep the default: one choice from name(),
    // newConfig() and defaultTitle(). The plugin kind offers nothing
    // without a library.
    void newItemChoices()
    {
        KindRegistry registry;
        registerKinds(registry);

        const std::vector<NewItemChoice> web = registry.find(QStringLiteral("web"))->newItemChoices();
        QCOMPARE(web.size(), size_t(1));
        QCOMPARE(web[0].kindId, QStringLiteral("web"));
        QCOMPARE(web[0].name, QStringLiteral("Web page"));
        QVERIFY(web[0].icon.isNull());
        QCOMPARE(web[0].config, QJsonObject());
        QCOMPARE(web[0].title, QString());

        const std::vector<NewItemChoice> markdown = registry.find(QStringLiteral("markdown"))->newItemChoices();
        QCOMPARE(markdown.size(), size_t(1));
        QCOMPARE(markdown[0].kindId, QStringLiteral("markdown"));
        QCOMPARE(markdown[0].name, QStringLiteral("Markdown"));
        QVERIFY(markdown[0].icon.isNull());
        QCOMPARE(markdown[0].config, QJsonObject());
        QCOMPARE(markdown[0].title, QStringLiteral("Notes"));

        QVERIFY(registry.find(QStringLiteral("plugin"))->newItemChoices().empty());

        // A kind of a later build gets the default too.
        const std::vector<NewItemChoice> fake = FakeKind().newItemChoices();
        QCOMPARE(fake.size(), size_t(1));
        QCOMPARE(fake[0].kindId, QStringLiteral("pdf"));
        QCOMPARE(fake[0].name, QStringLiteral("PDF"));
    }

    void namesAndIcons()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *web = registry.find(QStringLiteral("web"));
        const ItemKind *markdown = registry.find(QStringLiteral("markdown"));
        QVERIFY(web);
        QVERIFY(markdown);
        QCOMPARE(web->name(), QStringLiteral("Web page"));
        QCOMPARE(web->iconName(), QStringLiteral("page"));
        QCOMPARE(markdown->name(), QStringLiteral("Markdown"));
        QCOMPARE(markdown->iconName(), QStringLiteral("note"));
    }

    void webAddressIsTheSavedUrl()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *web = registry.find(QStringLiteral("web"));
        QVERIFY(web);
        const QJsonObject config{{QStringLiteral("url"), QStringLiteral("https://example.com/a#b")},
                                 {QStringLiteral("zoom"), 1.5}};
        QCOMPARE(web->address(config), QStringLiteral("https://example.com/a#b"));
        QCOMPARE(web->address({}), QString());
        // A url of the wrong type gives no address.
        QCOMPARE(web->address(QJsonObject{{QStringLiteral("url"), 3}}), QString());
    }

    void markdownHasNoAddress()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *markdown = registry.find(QStringLiteral("markdown"));
        QVERIFY(markdown);
        QCOMPARE(markdown->address(QJsonObject{{QStringLiteral("text"), QStringLiteral("# Notes")}}), QString());
        QCOMPARE(markdown->address(QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com")}}),
                 QString());
    }

    void webAcceptsHttpAndHttpsOnly()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *web = registry.find(QStringLiteral("web"));
        QVERIFY(web);
        QVERIFY(web->acceptsUrl(QUrl(QStringLiteral("https://www.example.com/docs/page?x=1#top"))));
        QVERIFY(web->acceptsUrl(QUrl(QStringLiteral("http://intranet:8080/"))));
        QVERIFY(web->acceptsUrl(QUrl(QStringLiteral("HTTPS://Example.com"))));
        QVERIFY(!web->acceptsUrl(QUrl()));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("ftp://example.com/file"))));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("file:///tmp/a.html"))));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("mailto:someone@example.com"))));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("javascript:alert(1)"))));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("https:///nohost"))));
        QVERIFY(!web->acceptsUrl(QUrl(QStringLiteral("example.com"))));
    }

    void webConfigFromUrl()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *web = registry.find(QStringLiteral("web"));
        QVERIFY(web);
        QCOMPARE(web->configFromUrl(QUrl(QStringLiteral("https://www.example.com/docs/page?x=1#top"))),
                 (QJsonObject{{QStringLiteral("url"), QStringLiteral("https://www.example.com/docs/page?x=1#top")}}));
        // An address the kind does not accept gives no configuration.
        QCOMPARE(web->configFromUrl(QUrl(QStringLiteral("ftp://example.com/file"))), QJsonObject());
        QCOMPARE(web->newConfig(), QJsonObject());
    }

    void webDefaultTitleIsTheHost()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *web = registry.find(QStringLiteral("web"));
        QVERIFY(web);
        const auto title = [web](const QString &url) {
            return web->defaultTitle(QJsonObject{{QStringLiteral("url"), url}});
        };
        QCOMPARE(title(QStringLiteral("https://www.example.com/docs")), QStringLiteral("example.com"));
        QCOMPARE(title(QStringLiteral("https://WWW.Example.com/")), QStringLiteral("example.com"));
        QCOMPARE(title(QStringLiteral("http://intranet:8080/")), QStringLiteral("intranet"));
        QCOMPARE(title(QStringLiteral("https://docs.qt.io/qt-6/")), QStringLiteral("docs.qt.io"));
        // Without a usable address there is no title.
        QCOMPARE(title(QStringLiteral("ftp://example.com/")), QString());
        QCOMPARE(web->defaultTitle({}), QString());
        // The configuration made from an address gives the same host.
        QCOMPARE(web->defaultTitle(web->configFromUrl(QUrl(QStringLiteral("https://www.qt.io")))),
                 QStringLiteral("qt.io"));
    }

    void markdownMembers()
    {
        KindRegistry registry;
        registerKinds(registry);
        const ItemKind *markdown = registry.find(QStringLiteral("markdown"));
        QVERIFY(markdown);
        QVERIFY(!markdown->acceptsUrl(QUrl(QStringLiteral("https://example.com"))));
        QVERIFY(!markdown->acceptsUrl(QUrl(QStringLiteral("file:///tmp/a.md"))));
        QCOMPARE(markdown->configFromUrl(QUrl(QStringLiteral("https://example.com"))), QJsonObject());
        QCOMPARE(markdown->newConfig(), QJsonObject());
        QCOMPARE(markdown->defaultTitle({}), QStringLiteral("Notes"));
        QCOMPARE(markdown->defaultTitle(QJsonObject{{QStringLiteral("text"), QStringLiteral("# Title")}}),
                 QStringLiteral("Notes"));
    }

    void usesProfile()
    {
        KindRegistry registry;
        registerKinds(registry);
        QVERIFY(registry.find(QStringLiteral("web"))->usesProfile());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->usesProfile());
        // The default, for kinds without a page.
        QVERIFY(!FakeKind().usesProfile());
    }

    void hasMobileVersion()
    {
        KindRegistry registry;
        registerKinds(registry);
        QVERIFY(registry.find(QStringLiteral("web"))->hasMobileVersion());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->hasMobileVersion());
        QVERIFY(!FakeKind().hasMobileVersion());
        QVERIFY(registry.find(QStringLiteral("web"))->hasZoom());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->hasZoom());
        QVERIFY(!FakeKind().hasZoom());
        QVERIFY(registry.find(QStringLiteral("web"))->hasNewerChrome());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->hasNewerChrome());
        QVERIFY(!FakeKind().hasNewerChrome());
        QVERIFY(registry.find(QStringLiteral("web"))->hasBrowserOnly());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->hasBrowserOnly());
        QVERIFY(!FakeKind().hasBrowserOnly());
        QVERIFY(registry.find(QStringLiteral("web"))->hasAutoRefresh());
        QVERIFY(!registry.find(QStringLiteral("markdown"))->hasAutoRefresh());
        QVERIFY(!FakeKind().hasAutoRefresh());
    }

    void viewKeys()
    {
        KindRegistry registry;
        registerKinds(registry);
        QCOMPARE(registry.find(QStringLiteral("web"))->viewKeys(),
                 (QStringList{QStringLiteral("url"), QStringLiteral("zoom"), QStringLiteral("mobile"),
                              QStringLiteral("newerChrome"), QStringLiteral("refresh")}));
        QCOMPARE(registry.find(QStringLiteral("markdown"))->viewKeys(), QStringList{QStringLiteral("text")});
        QVERIFY(FakeKind().viewKeys().isEmpty());
    }

    void viewsMadeByCreateView()
    {
        KindRegistry registry;
        registerKinds(registry);

        FakeItemContext webContext(QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/")}});
        std::unique_ptr<ItemView> web(registry.find(QStringLiteral("web"))->createView(webContext));
        QVERIFY(qobject_cast<WebView *>(web.get()));
        QVERIFY(web->isHeavy());
        QVERIFY(!web->isLoaded());
        QVERIFY(web->toolbar());
        QCOMPARE(web->currentUrl(), QUrl(QStringLiteral("https://example.com/")));

        // An item that opens only in the browser gets a light view without a
        // page; a temporary tab with the key still shows its page.
        const QJsonObject browserOnly{{QStringLiteral("url"), QStringLiteral("https://example.com/")},
                                      {QStringLiteral("browserOnly"), true}};
        FakeItemContext browserContext(browserOnly);
        std::unique_ptr<ItemView> inBrowser(registry.find(QStringLiteral("web"))->createView(browserContext));
        QVERIFY(qobject_cast<BrowserOnlyView *>(inBrowser.get()));
        QVERIFY(!inBrowser->isHeavy());
        QVERIFY(inBrowser->toolbar());
        QCOMPARE(inBrowser->currentUrl(), QUrl(QStringLiteral("https://example.com/")));
        FakeItemContext temporaryContext(browserOnly, QString());
        std::unique_ptr<ItemView> temporary(registry.find(QStringLiteral("web"))->createView(temporaryContext));
        QVERIFY(qobject_cast<WebView *>(temporary.get()));

        FakeItemContext noteContext(QJsonObject{{QStringLiteral("text"), QStringLiteral("# Note")}});
        std::unique_ptr<ItemView> note(registry.find(QStringLiteral("markdown"))->createView(noteContext));
        QVERIFY(qobject_cast<MarkdownView *>(note.get()));
        QVERIFY(!note->isHeavy());
        QVERIFY(note->isLoaded());
        QVERIFY(note->toolbar());
        QVERIFY(note->currentUrl().isEmpty());

        // The default is a light view with nothing in it.
        FakeItemContext fakeContext;
        std::unique_ptr<ItemView> fake(FakeKind().createView(fakeContext));
        QVERIFY(fake);
        QVERIFY(!fake->isHeavy());
        QCOMPARE(fake->toolbar(), nullptr);
    }

    void unknownIdGivesNull()
    {
        KindRegistry registry;
        registerKinds(registry);
        QCOMPARE(registry.find(QStringLiteral("pdf")), nullptr);
        QCOMPARE(registry.find(QString()), nullptr);
        QCOMPARE(registry.find(QStringLiteral("Web")), nullptr);
    }

    void addKeepsOrder()
    {
        KindRegistry registry;
        registerKinds(registry);
        registry.add(std::make_unique<FakeKind>());
        registry.add(nullptr);
        const std::vector<const ItemKind *> kinds = registry.all();
        QCOMPARE(kinds.size(), size_t(4));
        QCOMPARE(kinds[3]->id(), QStringLiteral("pdf"));
        QCOMPARE(registry.find(QStringLiteral("pdf")), kinds[3]);
    }
};

MP_WEB_TEST_MAIN(TestKindRegistry)
#include "tst_kind_registry.moc"
