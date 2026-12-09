#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <memory>

namespace mirantepages {

// Profiles > Manage Profiles… > Settings…: the settings of one profile,
// which the workspace keeps, so they are the same on every computer. For
// now it has one: report a newer Chrome version to sites, for sites that
// refuse the engine's. See docs/ui.md#profiles and decision 0054.
class ProfileSettingsDialog : public QDialog {
    Q_OBJECT
public:
    // engineMajor is the Chrome major version of Qt WebEngine, and suggested
    // the version offered when the profile reports none. Both are given so
    // tests do not depend on the engine or the date.
    ProfileSettingsDialog(const Profile &profile, int engineMajor, int suggested, QWidget *parent = nullptr);
    ~ProfileSettingsDialog() override;

    // The profile with the edited settings; its other fields as given.
    Profile value() const;

    // For tests.
    void setReportNewerChrome(bool on);
    void setChromeVersion(int major);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
