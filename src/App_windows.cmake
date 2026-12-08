# The executable's icon and version on Windows, from a resource file. See
# src/CMakeLists.txt.
configure_file("${PROJECT_SOURCE_DIR}/resources/app/mirantepages.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/mirantepages.rc" @ONLY)
target_sources(mirantepages PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/mirantepages.rc")
