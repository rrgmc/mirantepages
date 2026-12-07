#pragma once

#include <QDialog>
#include <QString>

#include <functional>
#include <memory>

namespace mirantepages {

// Settings > Install the Extension…: the steps to load the extension that
// the app's package carries, unpacked, in Chrome. It names the folder, with
// Show Folder, which opens it in the system's file manager, and Copy Address,
// which puts chrome://extensions on the clipboard, since Chrome does not let
// other programs open it. When the folder has no manifest.json, it says the
// extension was not found there and Show Folder is disabled. When the app
// runs from a disk image or a translocated path, it says to move the app to
// Applications first, since Chrome would load a folder that goes away. See
// docs/browser-extension.md#installing-the-extension and
// docs/plans/m5-finishing-and-release.md#part-5-install-the-extension.
class InstallExtensionDialog : public QDialog {
    Q_OBJECT
public:
    // folder is platform::extensionFolder() in the app; tests pass their own.
    // temporaryPlace is platform::runsFromTemporaryPlace() in the app.
    InstallExtensionDialog(const QString &folder, bool temporaryPlace, QWidget *parent = nullptr);
    ~InstallExtensionDialog() override;

    QString folder() const;
    bool folderFound() const;   // the folder holds a manifest.json
    QString stepsText() const;  // the text shown, for tests

    // What Show Folder calls with the folder. The default opens it with
    // QDesktopServices::openUrl(); tests replace it.
    void setFolderOpener(std::function<void(const QString &folder)> opener);

    // The buttons' actions, for tests.
    void showFolder();
    void copyAddress();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
