#pragma once

#include <QDialog>

class QKeySequence;
class QResizeEvent;
class QShowEvent;

#include <functional>
#include <memory>

namespace mirantepages {

class DeviceSettings;
class ExtensionServer;
class PluginLibrary;
namespace platform {
class HostRegistration;
}

// Settings… (Mirante Pages > Settings… on macOS): this computer's options, on
// tabs: General, Appearance, Pages, Downloads, and, when given what they
// need, Extension (docs/plans/m4-browser-extension.md#settings) and Plugins
// (docs/research/plugin-system.md#turning-plugins-on). See docs/ui.md#settings
// and decision 0111. OK writes the options of every tab.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    // registration and server may be null, as in tests of the page counts;
    // the Extension tab is shown only with both. They must outlive
    // the dialog.
    // plugins may be null, as in most tests; the Plugins tab is shown
    // only with it. It must outlive the dialog.
    explicit SettingsDialog(DeviceSettings &settings, QWidget *parent = nullptr,
                            platform::HostRegistration *registration = nullptr, ExtensionServer *server = nullptr,
                            PluginLibrary *plugins = nullptr);
    ~SettingsDialog() override;

    // Shows the Plugins tab, for a caller that sends the user to turn plugins
    // on. The dialog opens on General otherwise. Nothing without the tab.
    void showPluginsTab();
    // The Plugins tab. "Turn on plugins" takes effect on OK, as the
    // other options do: OK writes the setting and turns the library on or
    // off. File > Plugins… opens the Plugins dialog.
    bool pluginsEnabled() const;   // the box; false without the tab
    void setPluginsEnabled(bool on);   // as a click on the box
    // "Plugin developer mode", enabled while "Turn on plugins" is checked.
    // OK hands it to the library, which keeps it. See decision 0079.
    bool pluginDeveloperMode() const;   // the box; false without the tab
    void setPluginDeveloperMode(bool on);   // as a click on the box
    int loadAtOnce() const;
    int hiddenPageLimit() const;
    void setLoadAtOnce(int pages);         // for tests
    void setHiddenPageLimit(int pages);    // for tests
    int unloadHiddenAfter() const;         // minutes; 0 is Never
    void setUnloadHiddenAfter(int minutes);   // for tests
    bool pageIcons() const;                // "Show the pages' own icons"
    void setPageIcons(bool on);            // for tests
    int markdownFontSize() const;          // points; 0 is Default
    void setMarkdownFontSize(int points);  // for tests
    // The download folder: empty for the system's. Change… asks with the
    // folder chooser; Use Default empties it.
    QString downloadFolder() const;
    void setDownloadFolder(const QString &folder);   // for tests
    // Asks for a folder, starting at start; empty when cancelled. The
    // default is the system's folder dialog; tests answer instead.
    void setFolderChooser(std::function<QString(const QString &start)> choose);
    bool askWhereToSave() const;           // "Ask where to save each file"
    void setAskWhereToSave(bool on);       // for tests
    bool checkForUpdates() const;          // "Check for a newer version once a day"
    void setCheckForUpdates(bool on);      // for tests
    // The Appearance and General tabs. OK writes the appearance, the window
    // color, the hotkey and the tray choice. The caller applies the appearance, the
    // colour, and starting at sign-in, which the system keeps.
    Qt::ColorScheme appearance() const;
    void setAppearance(Qt::ColorScheme scheme);          // for tests
    // The colour of the window's frame, "#rrggbb"; empty for the system's.
    QString windowColour() const;
    void setWindowColour(const QString &colour);          // for tests
    // "Color the sidebar's tree too", enabled while a colour is chosen.
    bool windowColourOnTree() const;
    void setWindowColourOnTree(bool on);                  // for tests
    QKeySequence globalHotkey() const;
    void setGlobalHotkey(const QKeySequence &sequence);   // for tests
    bool closeToTray() const;
    void setCloseToTray(bool on);                        // for tests
    // Shows why the global hotkey could not be registered, or nothing if empty.
    void setHotkeyError(const QString &error);
    // Without a tray, "keep running in the tray" is off and cannot be changed.
    // The stored choice stays, for when a tray appears.
    void setTrayAvailable(bool available);
    // Shows "Start Mirante Pages when I sign in" with the system's state.
    // Without a call it stays hidden, as in tests and where it is not offered.
    void setStartAtSignIn(bool on);
    bool startAtSignIn() const;
    bool offersStartAtSignIn() const;
    // Shows "Clicking the Dock icon hides Mirante Pages when it is in front".
    // Without a call it stays hidden, as on Windows and Linux, in tests and
    // without a tray; OK then leaves the stored choice as it is.
    void offerDockClickHides();
    bool dockClickHides() const;
    void setDockClickHides(bool on);                     // for tests
    bool offersDockClickHides() const;

    void accept() override;                // writes the options of every tab

    // The Extension tab, for tests. Empty without it.
    QString hostStateText() const;
    QString extensionStateText() const;
    // Register and Unregister act at once, not on OK, and update the texts.
    // They do nothing, and their buttons are disabled, in an instance whose
    // server is not listening, since another instance serves the extension.
    void registerHost();
    void unregisterHost();

protected:
    // Keeps the dialog tall enough for its wrapped text at its width.
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
