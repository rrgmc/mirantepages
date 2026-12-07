// Tests KindRegistry and the kinds that registerKinds() adds: their order,
// ids, names, icons and addresses, and an unknown id.
#include "kinds/ItemKind.h"
#include "kinds/KindRegistry.h"

#include <QJsonObject>
#include <QTest>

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

    void webThenMarkdown()
    {
        KindRegistry registry;
        registerKinds(registry);
        const std::vector<const ItemKind *> kinds = registry.all();
        QCOMPARE(kinds.size(), size_t(2));
        QCOMPARE(kinds[0]->id(), QStringLiteral("web"));
        QCOMPARE(kinds[1]->id(), QStringLiteral("markdown"));
        QCOMPARE(registry.find(QStringLiteral("web")), kinds[0]);
        QCOMPARE(registry.find(QStringLiteral("markdown")), kinds[1]);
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
        QCOMPARE(kinds.size(), size_t(3));
        QCOMPARE(kinds[2]->id(), QStringLiteral("pdf"));
        QCOMPARE(registry.find(QStringLiteral("pdf")), kinds[2]);
    }
};

QTEST_GUILESS_MAIN(TestKindRegistry)
#include "tst_kind_registry.moc"
