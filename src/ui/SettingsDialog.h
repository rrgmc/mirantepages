#pragma once

#include <QDialog>

class QResizeEvent;

#include <memory>

namespace mirantepages {

class DeviceSettings;
class ExtensionServer;
namespace platform {
class HostRegistration;
}

// Settings… (Mirante Pages > Settings… on macOS): this computer's options:
// how many pages load at once when a tab group opens, the hidden page limit,
// and, when given the registration and the server, the browser extension.
// See docs/ui.md#settings and
// docs/plans/m4-browser-extension.md#settings.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    // registration and server may be null, as in tests of the page counts;
    // the extension's section is shown only with both. They must outlive
    // the dialog.
    explicit SettingsDialog(DeviceSettings &settings, QWidget *parent = nullptr,
                            platform::HostRegistration *registration = nullptr, ExtensionServer *server = nullptr);
    ~SettingsDialog() override;
    int loadAtOnce() const;
    int hiddenPageLimit() const;
    void setLoadAtOnce(int pages);         // for tests
    void setHiddenPageLimit(int pages);    // for tests
    void accept() override;                // writes both to the settings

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
