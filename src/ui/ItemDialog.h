#pragma once

#include "core/Entities.h"

#include <QDialog>

#include <QJsonObject>
#include <QKeySequence>

#include <functional>
#include <memory>
#include <vector>

namespace mirantepages {

class ItemIcons;
class KindRegistry;

// Creates or edits an item: its title, its title prefix (decision 0103), and
// for a kind that accepts addresses,
// such as a web page, its address. The address must be one the kind accepts;
// OK is refused otherwise, with a line saying why. A new item whose title is
// left empty takes the kind's defaultTitle(); an existing one refuses an
// empty title. Changing the address changes config through
// configFromUrl(), keeping the config's other keys. Renaming clears
// titleFromPage; changing the title prefix does not. An item of a kind this
// build does not know edits its title and title prefix only.
// For a kind that usesProfile(), and when profiles are given, the dialog
// has a profile choice whose first entry is inheritedText, such as "Same as
// tab group (Work)". For a kind with hasMobileVersion(), a check box sets
// config.mobile (decision 0041), and for a kind with hasNewerChrome(), one
// sets config.newerChrome (decision 0058), and for a kind with
// hasBrowserOnly(), one sets config.browserOnly (decision 0089). For a kind with hasAutoRefresh(),
// a Reload row sets config.refresh: "Every", a number, and seconds or
// minutes; off removes the key. These three are advanced settings: when the
// kind has any, the dialog has a General tab and an Advanced tab that holds
// them. A new advanced setting goes on the Advanced tab too.
//
// With setItemIcons(), it has an Icon row: Default Icon, Logo… and Image
// File…, and for an address with a host, "Use for every page of <host>",
// which sets the workspace's host icon instead. See docs/ui.md#item-icons.
//
// With setShortcutCheck(), it has a Shortcut row that records one key
// combination, for the keys that open the item (decision 0104). OK refuses
// keys that itemshortcuts::refusal() refuses or that the check names a user
// of, unless they are the item's keys as it opened.
class ItemDialog : public QDialog {
    Q_OBJECT
public:
    // isNew says whether the item is being created.
    ItemDialog(const Item &item, const KindRegistry &kinds, bool isNew, const std::vector<Profile> &profiles = {},
               const QString &inheritedText = {}, QWidget *parent = nullptr);
    ~ItemDialog() override;
    Item value() const;
    bool hasAddress() const;                 // whether the address field is shown
    void setTitle(const QString &title);     // for tests
    void setTitlePrefix(const QString &prefix);   // for tests
    void setAddress(const QString &address); // for tests
    bool hasProfile() const;                 // whether the profile choice is shown
    void setProfile(const QString &id);      // for tests; empty: none of its own
    bool hasMobileVersion() const;           // whether the mobile version check box is shown
    void setMobileVersion(bool on);          // for tests
    bool hasNewerChrome() const;             // whether the newer Chrome check box is shown
    void setNewerChrome(bool on);            // for tests
    bool hasAutoRefresh() const;             // whether the Reload row is shown
    void setAutoRefresh(int seconds);        // for tests; 0: off

    // Adds the Shortcut row. usedBy says who uses the keys already, as a
    // sentence to show, such as "These keys open Jira already."; empty when
    // no one does.
    void setShortcutCheck(std::function<QString(const QKeySequence &)> usedBy);
    bool hasShortcut() const;                    // whether the Shortcut row is shown
    void setShortcut(const QKeySequence &keys);  // for tests
    QString message() const;                     // for tests: why OK was refused, if shown

    // Adds the Icon row. hostIcons are the workspace's, as they are now.
    void setItemIcons(ItemIcons *icons, const QJsonObject &hostIcons);
    // The workspace's host icons after OK: those given to setItemIcons(),
    // with the change the dialog makes.
    QJsonObject hostIcons() const;
    // How Logo… and Image File… ask: the chosen slug, or the path of the
    // chosen file; empty when cancelled. The defaults open LogoPicker and a
    // file dialog. For tests.
    void setChooseLogo(std::function<QString(const QString &currentSlug)> choose);
    void setChooseImage(std::function<QString()> choose);
    // For tests: the Icon row's choice, as a stored value (empty for Default
    // Icon), and the host check box.
    QString iconChoice() const;
    QString iconText() const;               // the name the button shows
    void chooseDefaultIcon();
    void chooseLogo();
    void chooseImage();
    bool hasIconForHost() const;            // whether the host check box shows
    bool iconForHost() const;
    void setIconForHost(bool on);
    void accept() override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
