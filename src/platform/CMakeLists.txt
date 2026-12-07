# Adapted from mirante-core src/platform/CMakeLists.txt.
#
# Code that differs between Windows, macOS and Linux.
mp_add_library(mp_platform LIBS Qt6::Widgets)

# macOS code in Objective-C++, which the library's *.cpp glob leaves out.
if(APPLE)
    target_sources(mp_platform PRIVATE AttachedDialogsMac.mm)
    # The precompiled header is C++, which Objective-C++ cannot use.
    set_source_files_properties(AttachedDialogsMac.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(mp_platform PRIVATE "-framework AppKit")
endif()
