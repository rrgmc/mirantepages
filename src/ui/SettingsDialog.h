#pragma once

#include <QDialog>

#include <memory>

namespace mirantepages {

class DeviceSettings;

// Settings… (Mirante Pages > Settings… on macOS): this computer's options.
// M3 has how many pages load at once when a tab group opens, and the hidden
// page limit. M4 adds the browser extension. See docs/ui.md#settings.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(DeviceSettings &settings, QWidget *parent = nullptr);
    ~SettingsDialog() override;
    int loadAtOnce() const;
    int hiddenPageLimit() const;
    void setLoadAtOnce(int pages);         // for tests
    void setHiddenPageLimit(int pages);    // for tests
    void accept() override;                // writes both to the settings
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
