// Tests the names shown for tab groups, items and workspaces, with their
// fallbacks for an empty name.
#include "core/Entities.h"
#include "kinds/ItemKind.h"
#include "ui/DisplayNames.h"

#include <QJsonObject>
#include <QTest>

using namespace mirantepages;

namespace {

// A kind whose address is config.url and whose name is given.
class FakeKind : public ItemKind {
public:
    explicit FakeKind(const QString &name) : m_name(name) {}
    QString id() const override { return QStringLiteral("fake"); }
    QString name() const override { return m_name; }
    QString iconName() const override { return QStringLiteral("unknown"); }
    QString address(const QJsonObject &config) const override { return config.value(QStringLiteral("url")).toString(); }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return {}; }

private:
    QString m_name;
};

} // namespace

class TestDisplayNames : public QObject {
    Q_OBJECT

private slots:
    void tabGroupName()
    {
        TabGroup tabGroup;
        tabGroup.name = QStringLiteral("Review MR");
        QCOMPARE(displaynames::tabGroupName(tabGroup), QStringLiteral("Review MR"));
        tabGroup.name.clear();
        QCOMPARE(displaynames::tabGroupName(tabGroup), QStringLiteral("Untitled tab group"));
    }

    void itemTitle()
    {
        const FakeKind kind(QStringLiteral("Web page"));
        const FakeKind nameless{QString()};
        Item item;
        item.kind = QStringLiteral("fake");
        item.title = QStringLiteral("MR 13500");
        item.config.insert(QStringLiteral("url"), QStringLiteral("https://example.com/"));
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("MR 13500"));
        QCOMPARE(displaynames::itemTitle(item, nullptr), QStringLiteral("MR 13500"));

        // Without a title: the address, else the kind's name, else "Untitled".
        item.title.clear();
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("https://example.com/"));
        item.config = {};
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("Web page"));
        QCOMPARE(displaynames::itemTitle(item, &nameless), QStringLiteral("Untitled"));
        QCOMPARE(displaynames::itemTitle(item, nullptr), QStringLiteral("Untitled"));
    }

    // The title prefix comes first, with a space, as typed (decision 0103).
    void itemTitlePrefix()
    {
        const FakeKind kind(QStringLiteral("Web page"));
        Item item;
        item.kind = QStringLiteral("fake");
        item.title = QStringLiteral("MR 13500");
        item.titlePrefix = QStringLiteral("REVIEW:");
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("REVIEW: MR 13500"));
        item.titlePrefix = QStringLiteral("  [TESTING] ");
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("[TESTING] MR 13500"));
        // Before the fallback too.
        item.title.clear();
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("[TESTING] Web page"));
        // Spaces alone are no prefix.
        item.titlePrefix = QStringLiteral("   ");
        QCOMPARE(displaynames::itemTitle(item, &kind), QStringLiteral("Web page"));
    }

    void workspaceName()
    {
        WorkspaceInfo workspace;
        workspace.name = QStringLiteral("Sample workspace");
        QCOMPARE(displaynames::workspaceName(workspace), QStringLiteral("Sample workspace"));
        workspace.name.clear();
        QCOMPARE(displaynames::workspaceName(workspace), QStringLiteral("Untitled workspace"));
    }
};

QTEST_MAIN(TestDisplayNames)
#include "tst_display_names.moc"
