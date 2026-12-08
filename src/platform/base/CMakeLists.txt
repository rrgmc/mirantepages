# The part of the platform code that needs only Qt Core: the host's manifest
# for Chrome, starting the app from the host, and binary standard input and
# output. The native messaging host links it. See
# docs/plans/m4-browser-extension.md.
mp_add_library(mp_platform_base LIBS Qt6::Core)
# The registry functions that HostRegistration reads and deletes keys with.
if(WIN32)
    target_link_libraries(mp_platform_base PRIVATE advapi32)
endif()
# The source tree's built extension. Install the Extension… shows it when the
# app runs from the build folder, where no packaged extension is beside it.
# See AppFolders.h and decision 0029.
target_compile_definitions(mp_platform_base PRIVATE
    MP_EXTENSION_DIST_DIR="${PROJECT_SOURCE_DIR}/extension/dist")
