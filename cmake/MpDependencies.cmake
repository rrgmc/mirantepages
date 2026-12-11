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

    # QtKeychain: plugin secrets in the system's key store, built static for
    # Qt 6. On Linux it needs libsecret-1-dev and pkg-config, and links Qt
    # DBus for KWallet. See
    # docs/decisions/0074-plugin-secrets-in-the-system-key-store.md and
    # docs/plans/m8-plugins-network.md#qtkeychain.
    set(BUILD_WITH_QT5 OFF)
    set(BUILD_TRANSLATIONS OFF)
    set(BUILD_TEST_APPLICATION OFF)
    set(BUILD_QTQUICK_DEMO OFF)
    set(LIBSECRET_SUPPORT ON)
    set(USE_CREDENTIAL_STORE ON)
    set(USE_COMPAT_NAMING_SCHEME OFF)
    FetchContent_Declare(qtkeychain
        URL https://github.com/frankosterfeld/qtkeychain/archive/refs/tags/0.18.0.tar.gz
        URL_HASH SHA256=837af59f2b950760a73eff81ccae817f7d3051183b447438dc610bb984a41691
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(qtkeychain)
    # Built static, its generated export header still marks the API
    # dllimport on Windows unless this is defined, for it and for us.
    target_compile_definitions(qt6keychain PUBLIC QT6KEYCHAIN_STATIC_DEFINE)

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
