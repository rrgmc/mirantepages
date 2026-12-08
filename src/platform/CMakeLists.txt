# Adapted from mirante-core src/platform/CMakeLists.txt.
#
# Code that differs between Windows, macOS and Linux. The part that needs only
# Qt Core is the library mp_platform_base, in base/, so the native messaging
# host can use it without Qt Widgets. QHotkey gives the global hotkey.
add_subdirectory(base)
mp_add_library(mp_platform LIBS mp_platform_base Qt6::Widgets QHotkey::QHotkey EXCLUDE base)

# macOS code in Objective-C++, which the library's *.cpp glob leaves out, in
# Platform_macos.cmake.
mp_include_system_files(Platform)

# The window icon's PNG files, as :/app/mirantepages-<size>.png. Every system
# compiles them in, so the tests can find them; setAppIcon() leaves them unused
# on macOS. tools/make-icons.mjs draws them. With them is the macOS menu bar's
# icon, :/app/mirantepages-tray.svg, a bookmark drawn by hand to match.
set(app_icon_files "${PROJECT_SOURCE_DIR}/resources/app/icons/mirantepages-tray.svg")
foreach(size 16 24 32 48 64 128 256 512)
    list(APPEND app_icon_files "${PROJECT_SOURCE_DIR}/resources/app/icons/mirantepages-${size}.png")
endforeach()
qt_add_resources(mp_platform app_icons
    PREFIX "/app"
    BASE "${PROJECT_SOURCE_DIR}/resources/app/icons"
    FILES ${app_icon_files})
