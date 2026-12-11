# Login profiles, pages, the view pool and the single instance. See
# docs/web-views.md.
mp_add_library(mp_web LIBS mp_core mp_plugins mp_platform_base Qt6::Widgets Qt6::Network Qt6::WebEngineWidgets
    qt6keychain)
