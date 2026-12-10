#pragma once

#include <QUrl>

#include <functional>

namespace mirantepages {

class PluginLibrary;
class PluginProfiles;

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
};

} // namespace mirantepages
