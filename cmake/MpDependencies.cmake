# Adapted from mirante-core cmake/Dependencies.cmake.
#
# Third-party libraries fetched at configure time, each pinned to a release,
# built static and for Qt 6. mp_platform links them, so every CI build proves
# that they build.

include(FetchContent)

# Third-party code does not get the project's warning flags, and its own
# tests are not built. The variables are set in a function scope, so the
# project's own settings stay as they are.
function(mp_fetch_dependencies)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TESTING OFF)

    # QHotkey: the global hotkey. See
    # docs/decisions/0034-tray-global-hotkey-and-start-at-sign-in.md.
    set(QT_DEFAULT_MAJOR_VERSION 6 CACHE STRING "" FORCE)
    set(QHOTKEY_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(QHOTKEY_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(qhotkey
        URL https://github.com/Skycoder42/QHotkey/archive/refs/tags/1.5.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON)

    # QHotkey 1.5.0 asks for CMake 3.1, which CMake 4 refuses. This raises its
    # policy level to 3.5 while it is configured.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_MakeAvailable(qhotkey)
endfunction()

mp_fetch_dependencies()
