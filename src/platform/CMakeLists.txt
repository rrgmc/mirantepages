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
