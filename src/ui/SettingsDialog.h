#pragma once

#include <QDialog>
#include <QUrl>

class QKeySequence;
class QResizeEvent;

#include <functional>
#include <memory>

namespace mirantepages {

class DeviceSettings;
class EntityActions;
class ExtensionServer;
class PluginLibrary;
namespace platform {
class HostRegistration;
}

// Settings… (Mirante Pages > Settings… on macOS): this computer's options:
// how many pages load at once when a tab group opens, the hidden page limit,
// the appearance, the global hotkey, the tray and starting at sign-in, the
// daily check for updates, and,
// when given the registration and the server, the browser extension. See docs/ui.md#settings
// and docs/plans/m4-browser-extension.md#settings. With the plugin library,
// the experimental plugins (docs/research/plugin-system.md#turning-plugins-on).
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    // registration and server may be null, as in tests of the page counts;
    // the extension's section is shown only with both. They must outlive
    // the dialog.
    // plugins may be null, as in most tests; the Plugins section is shown
    // only with it. It must outlive the dialog.
    explicit SettingsDialog(DeviceSettings &settings, QWidget *parent = nullptr,
                            platform::HostRegistration *registration = nullptr, ExtensionServer *server = nullptr,
                            PluginLibrary *plugins = nullptr);
    ~SettingsDialog() override;

    // The Plugins section. "Turn on plugins" acts at once, not on OK, as
    // Register and Unregister do: it writes the setting and turns the
    // library on or off. Plugins… opens the Plugins dialog over Settings,
    // with these, which the window sets.
    void setPluginActions(EntityActions *actions);
    void setOpenUntrustedUrl(std::function<void(const QUrl &)> open);
    // Runs the Plugins dialog. The default calls exec(); tests record it.
    void setPluginsExec(std::function<void(QDialog &dialog)> exec);
    bool pluginsEnabled() const;   // the box; false without the section
    void setPluginsEnabled(bool on);   // as a click on the box
    void showPlugins();                // Plugins…; nothing while the box is off
    int loadAtOnce() const;
    int hiddenPageLimit() const;
    void setLoadAtOnce(int pages);         // for tests
    void setHiddenPageLimit(int pages);    // for tests
    int unloadHiddenAfter() const;         // minutes; 0 is Never
    void setUnloadHiddenAfter(int minutes);   // for tests
    bool pageIcons() const;                // "Show the pages' own icons"
    void setPageIcons(bool on);            // for tests
    bool checkForUpdates() const;          // "Check for a newer version once a day"
    void setCheckForUpdates(bool on);      // for tests
    // The Window section. OK writes the appearance, the hotkey and the tray
    // choice. The caller applies the appearance, and starting at sign-in,
    // which the system keeps.
    Qt::ColorScheme appearance() const;
    void setAppearance(Qt::ColorScheme scheme);          // for tests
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

    void accept() override;                // writes the counts and the Window section

    // The extension's section, for tests. Empty without it.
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

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
