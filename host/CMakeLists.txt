# mirantepages-host, the native messaging host that Chrome starts. It is a
# console program, linked to mp_host only, so it uses Qt Core and Qt Network
# and nothing else. It is built next to the app's executable: inside
# Contents/MacOS of the macOS bundle, so it is signed with the app, and in the
# app's folder elsewhere. The install puts it there too. See
# docs/browser-extension.md#native-messaging-host and decision 0030.
qt_add_executable(mirantepages-host main.cpp)
target_link_libraries(mirantepages-host PRIVATE mp_host)
mp_set_warnings(mirantepages-host)
if(APPLE)
    # The bundle's name comes from the app's OUTPUT_NAME, "Mirante Pages".
    set(_mp_host_dir "$<TARGET_BUNDLE_CONTENT_DIR:mirantepages>/MacOS")
elseif(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    # qt_standard_project_setup() sets this on Windows, to the top build
    # folder, so the app and the tests build there and find their DLLs.
    set(_mp_host_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
else()
    set(_mp_host_dir "${PROJECT_BINARY_DIR}/src")
endif()
set_target_properties(mirantepages-host PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_mp_host_dir}")
# Building the app builds the host.
add_dependencies(mirantepages mirantepages-host)
