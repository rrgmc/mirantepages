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

    # personal-ai-shared, the modules that the user's apps share: only
    # shared::update_check, which reads the update.json of the latest
    # release, without its tests. It asks for C++20 and CMake 3.25. See
    # docs/decisions/0052-check-for-updates-with-personal-ai-shared.md.
    set(PAS_BUILD_UPDATE_CHECK ON)
    FetchContent_Declare(personal_ai_shared
        URL https://github.com/RangelReale/personal-ai-shared/archive/refs/tags/v0.2.0.tar.gz
        URL_HASH SHA256=31c5a27e7372b66507f7f54f89ce211fe12e23c2e59aade7e205090e3d1ececd
        DOWNLOAD_EXTRACT_TIMESTAMP ON
        SOURCE_SUBDIR cpp)
    FetchContent_MakeAvailable(personal_ai_shared)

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
