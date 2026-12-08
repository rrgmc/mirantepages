# Adapted from mirante-core src/platform/CMakeLists.txt.
#
# Code that differs between Windows, macOS and Linux. The part that needs only
# Qt Core is the library mp_platform_base, in base/, so the native messaging
# host can use it without Qt Widgets.
add_subdirectory(base)
mp_add_library(mp_platform LIBS mp_platform_base Qt6::Widgets EXCLUDE base)

# macOS code in Objective-C++, which the library's *.cpp glob leaves out.
if(APPLE)
    target_sources(mp_platform PRIVATE AttachedDialogsMac.mm)
    # The precompiled header is C++, which Objective-C++ cannot use.
    set_source_files_properties(AttachedDialogsMac.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(mp_platform PRIVATE "-framework AppKit")
endif()

# The window icon's PNG files, as :/app/mirantepages-<size>.png. Every system
# compiles them in, so the tests can find them; setAppIcon() leaves them unused
# on macOS. tools/make-icons.mjs draws them.
set(app_icon_files)
foreach(size 16 24 32 48 64 128 256 512)
    list(APPEND app_icon_files "${PROJECT_SOURCE_DIR}/resources/app/icons/mirantepages-${size}.png")
endforeach()
qt_add_resources(mp_platform app_icons
    PREFIX "/app"
    BASE "${PROJECT_SOURCE_DIR}/resources/app/icons"
    FILES ${app_icon_files})
