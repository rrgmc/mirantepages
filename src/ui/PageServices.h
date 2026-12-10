#pragma once

namespace mirantepages {

class BrowserOpener;
class DeviceSettings;
class EntityActions;
class IconCache;
class ItemIcons;
class KindRegistry;
class Model;
class PageOwners;
class PageUnloader;
class ProfileManager;
class ViewPool;

// The services of this computer that pages need, made in main.cpp. Each may
// be null, as in tests: without a profile manager, pages use
// QWebEngineProfile::defaultProfile(); without a pool, nothing is unloaded;
// without an icon cache, tabs show their page's icon only once it loads;
// without an opener, Open in Browser does nothing; without an unloader,
// pages stay loaded while the app is hidden.
struct WebServices {
    ProfileManager *profiles = nullptr;
    ViewPool *pool = nullptr;
    IconCache *icons = nullptr;
    BrowserOpener *opener = nullptr;
    PageUnloader *unloader = nullptr;
};

// Everything a tab group view and its tabs use. The main window makes one
// and passes it to every TabArea, TabGroupView and InboxView. It outlives
// them all.
struct PageServices {
    const Model &model;
    const KindRegistry &kinds;
    EntityActions &actions;
    DeviceSettings &settings;
    WebServices web;
    // The icons items show; null in tests that do not need them, where
    // tabs show their page's icon or their kind's line icon.
    ItemIcons *itemIcons = nullptr;
    // Hands an item's page between tab group views, so it moves to and from
    // a focus tab group without a reload. TabArea sets it to its own while it
    // lives. Null, as in tests that do not need it: each view makes its own
    // pages.
    PageOwners *owners = nullptr;
};

} // namespace mirantepages
