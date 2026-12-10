# Adapted from mirante-core src/CMakeLists.txt.
#
# One static library per folder. Dependencies point downwards only:
# ui -> kinds -> web -> plugins -> core, ui -> bridge -> core, bridge -> host ->
# platform_base, and ui -> platform -> platform_base. See
# docs/plans/m1-app-skeleton.md, docs/plans/m3-tabs-and-pages.md and
# docs/plans/m4-browser-extension.md.

add_subdirectory(core)
add_subdirectory(plugins)
add_subdirectory(web)
add_subdirectory(kinds)
add_subdirectory(platform)
add_subdirectory(host)
add_subdirectory(bridge)
add_subdirectory(ui)

qt_add_executable(mirantepages WIN32 MACOSX_BUNDLE main.cpp)
# The executable's icon and version on Windows (App_windows.cmake), and the
# bundle's icon, identifier and version on macOS (App_macos.cmake). While the
# app runs on Windows and Linux, the window icon comes from
# resources/app/icons, through platform::setAppIcon(). tools/make-icons.mjs
# draws every icon.
mp_include_system_files(App)
target_link_libraries(mirantepages PRIVATE mp_ui)
# The icons are SVG files, which Qt loads with the plugins of Qt Svg. Linking
# it makes the deploy tools copy those plugins into the packages.
target_link_libraries(mirantepages PRIVATE Qt6::Svg)
mp_set_warnings(mirantepages)
