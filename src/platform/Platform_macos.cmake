# macOS code in Objective-C++, which mp_add_library's *.cpp glob leaves out,
# and the framework it calls. See src/platform/CMakeLists.txt.
target_sources(mp_platform PRIVATE AttachedDialogsMac.mm)
# The precompiled header is C++, which Objective-C++ cannot use.
set_source_files_properties(AttachedDialogsMac.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
target_link_libraries(mp_platform PRIVATE "-framework AppKit")
