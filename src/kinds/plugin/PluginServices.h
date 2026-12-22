#pragma once

#include <QUrl>

#include <functional>

namespace mirantepages {

class PluginAccounts;
class PluginLibrary;
class PluginNetwork;
class PluginProfiles;
class PluginSecrets;
struct AccountRequest;

// What the plugin kind uses, made in main.cpp. Tests may leave any of it
// null: with a null library the kind offers no new items, and every view is
// a placeholder.
struct PluginServices {
    PluginLibrary *library = nullptr;
    PluginProfiles *profiles = nullptr;
    // Open the Plugins dialog and Settings. MainWindow fills them, since
    // mp_kinds does not link mp_ui.
    std::function<void()> showPlugins;
    std::function<void()> showSettings;
    // Asks before opening an address that came from synced data: shows its
    // host and opens it only on OK. MainWindow fills it; null opens nothing.
    std::function<void(const QUrl &)> openUntrustedUrl;
    // fetch and secrets. Null, as in tests: those calls reject with
    // unavailable. Last, so the tests' aggregate initialisers of phase 1
    // keep working. See docs/plans/m8-plugins-network.md.
    PluginNetwork *network = nullptr;
    PluginSecrets *secrets = nullptr;
    // The accounts that plugins share (decision 0106). Null: every call that
    // needs them rejects with unavailable.
    PluginAccounts *accounts = nullptr;
    // Shows the app's dialog for an account that a page asks for, and calls
    // done once it closes, with whether it saved one. False when it cannot
    // show now, such as while another is open: done is then never called.
    // MainWindow fills it.
    std::function<bool(const AccountRequest &request, std::function<void(bool saved)> done)> requestAccount = nullptr;
};

} // namespace mirantepages
