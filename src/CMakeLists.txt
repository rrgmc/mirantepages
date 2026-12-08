# Adapted from mirante-core src/CMakeLists.txt.
#
# One static library per folder. Dependencies point downwards only:
# ui -> kinds -> web -> core, ui -> bridge -> core, bridge -> host ->
# platform_base, and ui -> platform -> platform_base. See
# docs/plans/m1-app-skeleton.md, docs/plans/m3-tabs-and-pages.md and
# docs/plans/m4-browser-extension.md.

add_subdirectory(core)
add_subdirectory(web)
add_subdirectory(kinds)
add_subdirectory(platform)
add_subdirectory(host)
add_subdirectory(bridge)
add_subdirectory(ui)

qt_add_executable(mirantepages WIN32 MACOSX_BUNDLE main.cpp)
# The executable's icon and version on Windows, and the bundle's icon,
# identifier and version on macOS. While the app runs on Windows and Linux, the
# window icon comes from resources/app/icons, through platform::setAppIcon().
# tools/make-icons.mjs draws every icon.
if(WIN32)
    configure_file("${PROJECT_SOURCE_DIR}/resources/app/mirantepages.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/generated/mirantepages.rc" @ONLY)
    target_sources(mirantepages PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/mirantepages.rc")
elseif(APPLE)
    set(bundle_icon "${PROJECT_SOURCE_DIR}/resources/app/mirantepages.icns")
    set_source_files_properties("${bundle_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(mirantepages PRIVATE "${bundle_icon}")
    set_target_properties(mirantepages PROPERTIES
        MACOSX_BUNDLE_ICON_FILE mirantepages.icns
        MACOSX_BUNDLE_GUI_IDENTIFIER com.rrgmc.mirantepages
        MACOSX_BUNDLE_BUNDLE_NAME "Mirante Pages"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "Copyright (c) 2026 Rangel Reale"
        # The bundle is "Mirante Pages.app", with that executable. See
        # decision 0029.
        OUTPUT_NAME "Mirante Pages")
endif()
target_link_libraries(mirantepages PRIVATE mp_ui)
# The icons are SVG files, which Qt loads with the plugins of Qt Svg. Linking
# it makes the deploy tools copy those plugins into the packages.
target_link_libraries(mirantepages PRIVATE Qt6::Svg)
mp_set_warnings(mirantepages)
