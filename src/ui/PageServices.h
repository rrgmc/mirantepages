#pragma once

namespace mirantepages {

class BrowserOpener;
class DeviceSettings;
class DownloadList;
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
    // Every download of the app, for the Downloads window and the toolbar's
    // Downloads button; without it, as in most tests, both stay away.
    DownloadList *downloads = nullptr;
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
    // Hand an item's page between views without a reload: owners between
    // tab groups, as when an item moves to another tab group, and
    // focusOwners between focus tab groups, as when Add to Focus moves an
    // item to another one. A page never goes from one kind of view to the
    // other: an item in a focus tab group has a page in each (decision
    // 0083). TabArea sets both to its own while it lives. Null, as in tests
    // that do not need them: each view makes its own pages.
    PageOwners *owners = nullptr;
    PageOwners *focusOwners = nullptr;
};

} // namespace mirantepages
