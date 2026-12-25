// Tests SettingsDialog: it shows the two page counts of DeviceSettings,
// keeps them within their limits, and writes them only on OK, as it does the
// daily check for updates. The General
// tab shows the global hotkey and the tray choice, writes them on OK,
// and shows starting at sign-in only when offered. The Extension tab
// has Install the Extension…; tst_dialogs tests the rest of that tab.
#include "../support/TestRegistry.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "platform/base/HostRegistration.h"
#include "platform/Shortcuts.h"
#include "ui/BrandColour.h"
#include "ui/FrameColour.h"
#include "ui/SettingsDialog.h"
#include "web/ProfileManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <memory>
#include <utility>
#include <vector>

using namespace mirantepages;

class TestSettingsDialog : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;

    QString iniPath() const { return dir->filePath(QStringLiteral("settings.ini")); }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
    }

    void cleanup() { dir.reset(); }

    void showsTheSettings()
    {
        DeviceSettings settings(iniPath());
        settings.setLoadAtOnce(5);
        settings.setHiddenPageLimit(20);
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.loadAtOnce(), 5);
        QCOMPARE(dialog.hiddenPageLimit(), 20);

        auto *load = dialog.findChild<QSpinBox *>(QStringLiteral("loadAtOnce"));
        auto *hidden = dialog.findChild<QSpinBox *>(QStringLiteral("hiddenPageLimit"));
        QVERIFY(load);
        QVERIFY(hidden);
        QCOMPARE(load->minimum(), 1);
        QCOMPARE(load->maximum(), 10);
        QCOMPARE(hidden->minimum(), 0);
        QCOMPARE(hidden->maximum(), 100);
    }

    void defaults()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.loadAtOnce(), 3);
        QCOMPARE(dialog.hiddenPageLimit(), 12);
    }

    void limits()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(0);
        QCOMPARE(dialog.loadAtOnce(), 1);
        dialog.setLoadAtOnce(50);
        QCOMPARE(dialog.loadAtOnce(), 10);
        dialog.setHiddenPageLimit(-5);
        QCOMPARE(dialog.hiddenPageLimit(), 0);
        dialog.setHiddenPageLimit(500);
        QCOMPARE(dialog.hiddenPageLimit(), 100);
    }

    void okWrites()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(7);
        dialog.setHiddenPageLimit(0);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(settings.loadAtOnce(), 7);
        QCOMPARE(settings.hiddenPageLimit(), 0);
        QCOMPARE(DeviceSettings(iniPath()).loadAtOnce(), 7);
    }

    void cancelWritesNothing()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(7);
        dialog.setHiddenPageLimit(40);
        dialog.reject();
        QCOMPARE(settings.loadAtOnce(), 3);
        QCOMPARE(settings.hiddenPageLimit(), 12);
    }

    // The minutes hidden before pages unload: 5 by default, 0 shown as Never,
    // written by OK.
    void unloadHiddenAfter()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.unloadHiddenAfter(), 5);
        auto *box = dialog.findChild<QSpinBox *>(QStringLiteral("unloadHiddenAfter"));
        QVERIFY(box);
        QCOMPARE(box->minimum(), 0);
        QCOMPARE(box->maximum(), 240);
        dialog.setUnloadHiddenAfter(0);
        QCOMPARE(box->text(), QStringLiteral("Never"));
        dialog.accept();
        QCOMPARE(settings.unloadHiddenAfter(), 0);
    }

    void checkForUpdatesShowsAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        {
            SettingsDialog dialog(settings);
            auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("checkForUpdates"));
            QVERIFY(box);
            QVERIFY(box->isChecked());   // on by default
            dialog.setCheckForUpdates(false);
            dialog.reject();
            QVERIFY(settings.checkForUpdates());
        }
        SettingsDialog dialog(settings);
        dialog.setCheckForUpdates(false);
        dialog.accept();
        QVERIFY(!settings.checkForUpdates());
        QVERIFY(!SettingsDialog(settings).checkForUpdates());
    }

    void askWhereToSaveShowsAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        {
            SettingsDialog dialog(settings);
            auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("askWhereToSave"));
            QVERIFY(box);
            QVERIFY(!box->isChecked());   // off by default, as in Chrome
            dialog.setAskWhereToSave(true);
            dialog.reject();
            QVERIFY(!settings.askWhereToSave());
        }
        SettingsDialog dialog(settings);
        dialog.setAskWhereToSave(true);
        dialog.accept();
        QVERIFY(settings.askWhereToSave());
        QVERIFY(SettingsDialog(settings).askWhereToSave());
    }

    // Change… sets the folder the chooser gives; Use Default goes back to
    // the system's; OK writes it.
    void downloadFolderChangesAndOkWritesIt()
    {
        QTemporaryDir chosen;
        QVERIFY(chosen.isValid());
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        auto *field = dialog.findChild<QLineEdit *>(QStringLiteral("downloadFolder"));
        auto *change = dialog.findChild<QPushButton *>(QStringLiteral("changeDownloadFolder"));
        auto *useDefault = dialog.findChild<QPushButton *>(QStringLiteral("defaultDownloadFolder"));
        QVERIFY(field && change && useDefault);
        QCOMPARE(field->text(), QDir::toNativeSeparators(systemDownloadFolder()));
        QVERIFY(!useDefault->isEnabled());

        QStringList starts;
        dialog.setFolderChooser([&](const QString &start) {
            starts << start;
            return QString();   // cancelled
        });
        change->click();
        QCOMPARE(starts, QStringList{systemDownloadFolder()});
        QVERIFY(dialog.downloadFolder().isEmpty());

        dialog.setFolderChooser([&](const QString &) { return chosen.path(); });
        change->click();
        QCOMPARE(dialog.downloadFolder(), QDir(chosen.path()).absolutePath());
        QCOMPARE(field->text(), QDir::toNativeSeparators(QDir(chosen.path()).absolutePath()));
        QVERIFY(useDefault->isEnabled());
        dialog.accept();
        QCOMPARE(settings.downloadFolder(), QDir(chosen.path()).absolutePath());

        SettingsDialog again(settings);
        QCOMPARE(again.downloadFolder(), QDir(chosen.path()).absolutePath());
        again.findChild<QPushButton *>(QStringLiteral("defaultDownloadFolder"))->click();
        QVERIFY(again.downloadFolder().isEmpty());
        // The system's folder chosen by hand is the default too.
        again.setDownloadFolder(systemDownloadFolder());
        QVERIFY(again.downloadFolder().isEmpty());
        again.accept();
        QVERIFY(settings.downloadFolder().isEmpty());
    }

    // Each option is on its tab, and the dialog opens on General, with no
    // focus in the hotkey's field, which would take the next key.
    void tabsHoldTheOptions()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("tabs"));
        QVERIFY(tabs);
        // Extension and Plugins need what the constructor was not given.
        QCOMPARE(tabs->count(), 4);
        QCOMPARE(tabs->currentIndex(), 0);
        const std::vector<std::pair<QString, QStringList>> expected = {
            {QStringLiteral("General"),
             {QStringLiteral("globalHotkey"), QStringLiteral("closeToTray"), QStringLiteral("dockClickHides"),
              QStringLiteral("startAtSignIn"), QStringLiteral("checkForUpdates")}},
            {QStringLiteral("Appearance"),
             {QStringLiteral("appearance"), QStringLiteral("windowColour"), QStringLiteral("windowColourOnTree"),
              QStringLiteral("pageIcons"), QStringLiteral("markdownFontSize")}},
            {QStringLiteral("Pages"),
             {QStringLiteral("loadAtOnce"), QStringLiteral("hiddenPageLimit"), QStringLiteral("unloadHiddenAfter")}},
            {QStringLiteral("Downloads"), {QStringLiteral("downloadFolder"), QStringLiteral("askWhereToSave")}},
        };
        for (int i = 0; i < int(expected.size()); ++i) {
            QCOMPARE(tabs->tabText(i), expected[i].first);
            for (const QString &name : expected[i].second) {
                auto *widget = dialog.findChild<QWidget *>(name);
                QVERIFY2(widget, qPrintable(name));
                QVERIFY2(tabs->widget(i)->isAncestorOf(widget), qPrintable(name));
            }
        }
        dialog.showPluginsTab();   // no such tab
        QCOMPARE(tabs->currentIndex(), 0);
        QCOMPARE(dialog.focusWidget(), tabs->tabBar());
    }

    void generalTabShowsTheSettings()
    {
        DeviceSettings settings(iniPath());
        settings.setGlobalHotkey(QStringLiteral("Ctrl+Alt+P"));
        settings.setCloseToTray(true);
        SettingsDialog dialog(settings);
        auto *section = dialog.findChild<QWidget *>(QStringLiteral("generalPage"));
        QVERIFY(section);
        QCOMPARE(dialog.globalHotkey(), QKeySequence(QStringLiteral("Ctrl+Alt+P")));
        QVERIFY(dialog.closeToTray());
        auto *startAtSignIn = section->findChild<QCheckBox *>(QStringLiteral("startAtSignIn"));
        QVERIFY(startAtSignIn);
        QVERIFY(startAtSignIn->isHidden());
        QVERIFY(!dialog.offersStartAtSignIn());

        dialog.setStartAtSignIn(true);
        QVERIFY(!startAtSignIn->isHidden());
        QVERIFY(dialog.startAtSignIn());
        QVERIFY(dialog.offersStartAtSignIn());
    }

    // Default, then sizes in points; a size outside the list shows too.
    void markdownFontSizeShowsAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        {
            SettingsDialog dialog(settings);
            auto *box = dialog.findChild<QComboBox *>(QStringLiteral("markdownFontSize"));
            QVERIFY(box);
            QCOMPARE(box->currentText(), QStringLiteral("Default"));
            dialog.setMarkdownFontSize(18);
            dialog.reject();
            QCOMPARE(settings.markdownFontSize(), 0);
            dialog.accept();
            QCOMPARE(settings.markdownFontSize(), 18);
        }
        settings.setMarkdownFontSize(17);
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.markdownFontSize(), 17);
        dialog.setMarkdownFontSize(0);
        dialog.accept();
        QCOMPARE(settings.markdownFontSize(), 0);
    }

    void windowColourShowsAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        settings.setWindowColour(QStringLiteral("#123456"));
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.windowColour(), QStringLiteral("#123456"));
        auto *onTree = dialog.findChild<QCheckBox *>(QStringLiteral("windowColourOnTree"));
        QVERIFY(onTree);
        QVERIFY(onTree->isChecked());
        dialog.setWindowColour(QString());
        QVERIFY(!onTree->isEnabled());
        dialog.setWindowColour(QStringLiteral("#f2b83a"));
        QVERIFY(onTree->isEnabled());
        dialog.setWindowColourOnTree(false);
        QCOMPARE(settings.windowColour(), QStringLiteral("#123456"));
        dialog.accept();
        QCOMPARE(settings.windowColour(), QStringLiteral("#f2b83a"));
        QVERIFY(!settings.windowColourOnTree());
        SettingsDialog none(settings);
        none.setWindowColour(QString());
        none.accept();
        QVERIFY(settings.windowColour().isEmpty());
    }

    // The window has colours of its own, not the strong ones of the groups.
    void windowColourOffersItsPresets()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        auto *chooser = dialog.findChild<QWidget *>(QStringLiteral("windowColour"));
        QVERIFY(chooser);
        const QStringList &presets = framecolour::presets();
        for (int i = 0; i < int(presets.size()); ++i) {
            auto *swatch = chooser->findChild<QToolButton *>(QStringLiteral("colourSwatch%1").arg(i));
            QVERIFY(swatch);
            swatch->click();
            QCOMPARE(dialog.windowColour(), presets.at(i));
            QVERIFY(contrastRatio(QColor(presets.at(i)), framecolour::textOn(QColor(presets.at(i)))) >= 7.0);
        }
        QVERIFY(!chooser->findChild<QToolButton *>(QStringLiteral("colourSwatch%1").arg(presets.size())));
        QVERIFY(chooser->findChild<QToolButton *>(QStringLiteral("customColour"))->isHidden());
    }

    void windowOptionsDefaults()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.globalHotkey(), platform::defaultGlobalHotkey());
        QVERIFY(!dialog.closeToTray());
        QCOMPARE(dialog.appearance(), Qt::ColorScheme::Unknown);
    }

    void appearanceShowsAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        settings.setAppearance(Qt::ColorScheme::Dark);
        {
            SettingsDialog dialog(settings);
            auto *box = dialog.findChild<QComboBox *>(QStringLiteral("appearance"));
            QVERIFY(box);
            QCOMPARE(box->count(), 3);
            QCOMPARE(box->currentText(), QStringLiteral("Dark"));
            dialog.setAppearance(Qt::ColorScheme::Light);
            dialog.reject();
            QCOMPARE(settings.appearance(), Qt::ColorScheme::Dark);
        }
        SettingsDialog dialog(settings);
        dialog.setAppearance(Qt::ColorScheme::Unknown);
        dialog.accept();
        QCOMPARE(settings.appearance(), Qt::ColorScheme::Unknown);
    }

    void clearEmptiesTheHotkeyAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        auto *clear = dialog.findChild<QPushButton *>(QStringLiteral("clearGlobalHotkey"));
        QVERIFY(clear);
        clear->click();
        QVERIFY(dialog.globalHotkey().isEmpty());
        dialog.setCloseToTray(true);
        dialog.accept();
        QCOMPARE(settings.globalHotkey(QStringLiteral("standard")), QString());
        QVERIFY(settings.closeToTray());
    }

    void okWritesTheHotkey()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setGlobalHotkey(QKeySequence(QStringLiteral("Ctrl+Alt+P")));
        dialog.accept();
        QCOMPARE(settings.globalHotkey(QStringLiteral("standard")), QStringLiteral("Ctrl+Alt+P"));
    }

    void cancelKeepsTheWindowSettings()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setGlobalHotkey(QKeySequence(QStringLiteral("Ctrl+Alt+P")));
        dialog.setCloseToTray(true);
        dialog.reject();
        QCOMPARE(settings.globalHotkey(QStringLiteral("standard")), QStringLiteral("standard"));
        QVERIFY(!settings.closeToTray());
    }

    // Without a tray the box is off and disabled, and OK keeps the stored
    // choice for when a tray appears.
    void withoutTrayTheChoiceStays()
    {
        DeviceSettings settings(iniPath());
        settings.setCloseToTray(true);
        SettingsDialog dialog(settings);
        dialog.setTrayAvailable(false);
        auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("closeToTray"));
        QVERIFY(box);
        QVERIFY(!box->isEnabled());
        QVERIFY(!dialog.closeToTray());
        dialog.accept();
        QVERIFY(settings.closeToTray());
    }

    // The Dock box shows only when offered, and OK writes it only then.
    void dockClickHidesIsOfferedAndOkWritesIt()
    {
        DeviceSettings settings(iniPath());
        {
            SettingsDialog dialog(settings);
            auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("dockClickHides"));
            QVERIFY(box);
            QVERIFY(box->isHidden());
            QVERIFY(!dialog.offersDockClickHides());
            dialog.setDockClickHides(true);
            dialog.accept();
            QVERIFY(!settings.dockClickHides());
        }
        SettingsDialog dialog(settings);
        dialog.offerDockClickHides();
        auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("dockClickHides"));
        QVERIFY(!box->isHidden());
        QVERIFY(!dialog.dockClickHides());
        dialog.setDockClickHides(true);
        dialog.accept();
        QVERIFY(settings.dockClickHides());
        QVERIFY(SettingsDialog(settings).dockClickHides());
    }

    void hotkeyError()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        auto *error = dialog.findChild<QLabel *>(QStringLiteral("globalHotkeyError"));
        QVERIFY(error);
        QVERIFY(error->isHidden());
        dialog.setHotkeyError(QStringLiteral("Taken"));
        QVERIFY(!error->isHidden());
        QCOMPARE(error->text(), QStringLiteral("Taken"));
        dialog.setHotkeyError(QString());
        QVERIFY(error->isHidden());
    }

    void installExtensionButton()
    {
        DeviceSettings settings(iniPath());
        Model model;
        ExtensionServer server(model, settings);
        platform::HostRegistration registration(QStringLiteral("com.rrgmc.mirantepages"),
                                                QStringLiteral("dnhfgobemfcoaoakclcnjdgeiiilgkgg"),
                                                dir->filePath(QStringLiteral("app/mirantepages-host")));
        registration.setManifestFolder(dir->filePath(QStringLiteral("hosts")));
        // Only read; the key does not exist.
        registration.setRegistryKey(test::testRegistryKey(QStringLiteral("settings-dialog")));

        SettingsDialog dialog(settings, nullptr, &registration, &server);
        auto *section = dialog.findChild<QWidget *>(QStringLiteral("extensionPage"));
        QVERIFY(section);
        auto *install = section->findChild<QPushButton *>(QStringLiteral("installExtension"));
        QVERIFY(install);
        QCOMPARE(install->text(), QStringLiteral("Install the Extension…"));
        // It does not depend on whether this instance serves the extension.
        QVERIFY(!server.isListening());
        QVERIFY(install->isEnabled());

        // Without the Extension tab there is no button.
        SettingsDialog none(settings);
        QVERIFY(!none.findChild<QPushButton *>(QStringLiteral("installExtension")));
    }
};

QTEST_MAIN(TestSettingsDialog)
#include "tst_settings_dialog.moc"
