# macOS code in Objective-C++, which mp_add_library's *.cpp glob leaves out,
# and the frameworks it calls. See src/platform/CMakeLists.txt.
set(mac_sources ActiveSpace_macos.mm AttachedDialogs_macos.mm LoginItem_macos.mm TitleBarColour_macos.mm Tray_macos.mm)
target_sources(mp_platform PRIVATE ${mac_sources})
# The files copied from Mirante's tray, sign-in and desktop code use ARC, and
# so does the title bar's.
set_source_files_properties(ActiveSpace_macos.mm LoginItem_macos.mm TitleBarColour_macos.mm Tray_macos.mm
    PROPERTIES COMPILE_OPTIONS -fobjc-arc)
# The precompiled header is C++, which Objective-C++ cannot use.
set_source_files_properties(${mac_sources} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
target_link_libraries(mp_platform PRIVATE "-framework AppKit" "-framework ServiceManagement")
