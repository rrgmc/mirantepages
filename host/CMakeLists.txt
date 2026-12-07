# mirantepages-host, the native messaging host that Chrome starts. It is a
# console program, linked to mp_host only, so it uses Qt Core and Qt Network
# and nothing else. It is placed next to the app's executable: inside
# Contents/MacOS of the macOS bundle, so it is signed with the app, and in the
# app's folder elsewhere. See docs/browser-extension.md#native-messaging-host.
qt_add_executable(mirantepages-host main.cpp)
target_link_libraries(mirantepages-host PRIVATE mp_host)
mp_set_warnings(mirantepages-host)
if(APPLE)
    set(_mp_host_dir "${PROJECT_BINARY_DIR}/src/Mirante Pages.app/Contents/MacOS")
else()
    set(_mp_host_dir "${PROJECT_BINARY_DIR}/src")
endif()
set_target_properties(mirantepages-host PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_mp_host_dir}")
# Building the app builds the host.
add_dependencies(mirantepages mirantepages-host)
