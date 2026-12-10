// Tests PluginNoticeBar: hidden at first; shown for plugins that are not
// installed or older here, naming them in the list's order; hidden when all
// are installed or the list is empty; names shown as plain text; Plugins…
// and the close button; and UpdateBar's look.
#include "ui/PluginNoticeBar.h"

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

using namespace mirantepages;

namespace {

PluginLibrary::WorkspaceUse use(const QString &id, const QString &name, PluginLibrary::UseState state)
{
    PluginLibrary::WorkspaceUse result;
    result.entry.id = id;
    result.entry.name = name;
    result.entry.version = QStringLiteral("1.0.0");
    result.state = state;
    return result;
}

} // namespace

class TestPluginNoticeBar : public QObject {
    Q_OBJECT

private slots:
    void hiddenAtFirst()
    {
        PluginNoticeBar bar;
        QVERIFY(bar.isHidden());
        QVERIFY(bar.text().isEmpty());
    }

    void namesMissingAndOlderPluginsInOrder()
    {
        PluginNoticeBar bar;
        bar.showFor({
            use(QStringLiteral("notes-board"), QStringLiteral("Notes board"), PluginLibrary::UseState::Older),
            use(QStringLiteral("hello"), QStringLiteral("Hello"), PluginLibrary::UseState::Installed),
            use(QStringLiteral("clock"), QStringLiteral("Clock"), PluginLibrary::UseState::NotInstalled),
        });
        QVERIFY(!bar.isHidden());
        QCOMPARE(bar.text(), QStringLiteral("This workspace uses plugins that are missing or out of date on this "
                                            "computer: Notes board, Clock."));
    }

    void hiddenWhenAllAreInstalled()
    {
        PluginNoticeBar bar;
        bar.showFor({use(QStringLiteral("clock"), QStringLiteral("Clock"), PluginLibrary::UseState::NotInstalled)});
        QVERIFY(!bar.isHidden());
        bar.showFor({use(QStringLiteral("hello"), QStringLiteral("Hello"), PluginLibrary::UseState::Installed)});
        QVERIFY(bar.isHidden());
        bar.showFor({use(QStringLiteral("clock"), QStringLiteral("Clock"), PluginLibrary::UseState::Older)});
        QVERIFY(!bar.isHidden());
        bar.showFor({});
        QVERIFY(bar.isHidden());
    }

    // The names come from the synced workspace file.
    void namesArePlainText()
    {
        PluginNoticeBar bar;
        bar.showFor({use(QStringLiteral("x"), QStringLiteral("<b>Bold</b>"), PluginLibrary::UseState::NotInstalled)});
        auto *label = bar.findChild<QLabel *>(QStringLiteral("pluginNoticeText"));
        QVERIFY(label);
        QCOMPARE(label->textFormat(), Qt::PlainText);
        QVERIFY(bar.text().contains(QStringLiteral("<b>Bold</b>")));
    }

    void pluginsAndClose()
    {
        PluginNoticeBar bar;
        bar.showFor({use(QStringLiteral("clock"), QStringLiteral("Clock"), PluginLibrary::UseState::NotInstalled)});
        QSignalSpy spy(&bar, &PluginNoticeBar::pluginsRequested);
        auto *plugins = bar.findChild<QPushButton *>(QStringLiteral("pluginNoticePlugins"));
        QVERIFY(plugins);
        QCOMPARE(plugins->text(), QStringLiteral("Plugins…"));
        plugins->click();
        QCOMPARE(spy.count(), 1);
        auto *close = bar.findChild<QToolButton *>(QStringLiteral("pluginNoticeClose"));
        QVERIFY(close);
        close->click();
        QVERIFY(bar.isHidden());
    }

    void looksLikeTheUpdateBar()
    {
        PluginNoticeBar bar;
        QCOMPARE(bar.frameShape(), QFrame::NoFrame);
        QVERIFY(bar.autoFillBackground());
    }
};

QTEST_MAIN(TestPluginNoticeBar)
#include "tst_plugin_notice_bar.moc"
