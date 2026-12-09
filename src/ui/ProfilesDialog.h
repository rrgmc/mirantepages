// Adapted from mirante-core src/ui/ProfilesDialog.h.
#pragma once

#include "core/Entities.h"

#include <QDialog>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace mirantepages {

// Profiles > Manage Profiles…: the workspace's profiles, with Add…,
// Rename…, Settings…, Delete…, Set as Default and Clear Data…. Settings…
// opens the ProfileSettingsDialog. A new profile gets a
// UUID. The last profile cannot be deleted; deleting the default makes the
// first remaining one the default. Clear Data… asks first, then runs at
// once, since it changes only this computer. See docs/ui.md#profiles.
class ProfilesDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProfilesDialog(const WorkspaceInfo &workspace, QWidget *parent = nullptr);
    ~ProfilesDialog() override;

    // The workspace with the edited profiles and default; every other field
    // as given.
    WorkspaceInfo value() const;
    // The ids deleted in the dialog, whose logins the window then removes
    // with ProfileManager::removeProfile().
    QStringList removedProfiles() const;

    // Clears a profile's logins on this computer. The window passes
    // ProfileManager::clearProfile(). Without it, Clear Data… is disabled.
    void setClearData(std::function<void(const QString &profileId)> clear);
    // Asks the user, as before deleting or clearing. The default shows a
    // message box; tests answer.
    void setConfirm(std::function<bool(const QString &question)> confirm);
    // Asks for a name, as for Add… and Rename…. The default shows an input
    // dialog; tests answer. Empty cancels.
    void setAskName(std::function<QString(const QString &title, const QString &current)> ask);

    // Edits a profile's settings, as Settings… does: the edited profile, or
    // nothing if cancelled. The default shows the ProfileSettingsDialog;
    // tests answer.
    void setEditSettings(std::function<std::optional<Profile>(const Profile &profile)> edit);

    // The commands, for tests: each acts on the profile with this id.
    QString addProfile();   // the new id, or empty if cancelled
    void renameProfile(const QString &id);
    void editSettings(const QString &id);
    void deleteProfile(const QString &id);
    void setDefault(const QString &id);
    void clearData(const QString &id);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
