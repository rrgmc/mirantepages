# Adapted from mirante-core CMakeLists.txt.
cmake_minimum_required(VERSION 3.25)

# Lets CMAKE_MSVC_DEBUG_INFORMATION_FORMAT below take effect. It must come
# before project().
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()

# Qt 6.10 needs macOS 13. It must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "The oldest macOS the app runs on")

# The version is kept in the file VERSION, as X.Y.Z.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MP_VERSION LIMIT_COUNT 1)
string(STRIP "${MP_VERSION}" MP_VERSION)
if(NOT MP_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "VERSION holds \"${MP_VERSION}\", not X.Y.Z")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(mirantepages
    VERSION ${MP_VERSION}
    DESCRIPTION "Keeps web pages organised by work, and opens them as tabs"
    HOMEPAGE_URL "https://github.com/rrgmc/mirantepages"
    # C for miniz, in third_party/miniz.
    LANGUAGES C CXX)

# C++20, which shared::update_check asks of what links it. See decision 0051.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MP_WERROR "Treat compiler warnings as errors" OFF)
option(MP_PCH "Compile with precompiled Qt and standard headers" ON)

# Each worktree has its own build folder, since a CMake build folder belongs to
# one source folder. ccache, where it is installed, shares the compiling between
# them. It cannot cache MSVC's separate debug files, so objects hold their debug
# information. ccache caches files compiled with a precompiled header only
# with this sloppiness, which ccache 4.8 and later take on the command line.
find_program(MP_CCACHE_PROGRAM ccache)
if(MP_CCACHE_PROGRAM)
    set(_mp_ccache_default ON)
else()
    set(_mp_ccache_default OFF)
endif()
option(MP_CCACHE "Compile through ccache" ${_mp_ccache_default})
if(MP_CCACHE AND MP_CCACHE_PROGRAM)
    message(STATUS "Compiling through ${MP_CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${MP_CCACHE_PROGRAM}"
        "sloppiness=pch_defines,time_macros,include_file_mtime,include_file_ctime")
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
endif()

# The presets pass $env{QT_ROOT_DIR} as CMAKE_PREFIX_PATH. Without it, Qt may
# still be found elsewhere; if not, say what to set. See
# docs/decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md.
if("$ENV{QT_ROOT_DIR}" STREQUAL "")
    find_package(Qt6 6.10 QUIET COMPONENTS Core)
    if(NOT Qt6_FOUND)
        message(FATAL_ERROR
            "Qt 6.10 was not found. Set the environment variable QT_ROOT_DIR to the Qt folder, "
            "such as ~/Qt/6.10.3/macos, then configure again.")
    endif()
endif()

# A Qt module is added in the milestone that first uses it (decision 0024).
# M3 adds WebEngineWidgets for the pages, and Network for the single
# instance's local server. M7 adds WebChannel for the plugins' API.
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Svg Test Network WebEngineWidgets WebChannel)
qt_standard_project_setup()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(MpTargets)
# QHotkey, fetched at configure time.
include(MpDependencies)
# The bin folder of each build, a copy that runs without Qt on PATH. See
# decision 0028.
include(MpDeploy)
# The install and the packages: MP_EXTENSION_DIST, the built extension that
# the install copies, and on macOS MP_MACOS_DISTRIBUTION_IDENTITY, the
# certificate that signs the installed app. See decision 0030.
include(MpInstall)

enable_testing()

configure_file(cmake/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)

# miniz, which plugins read and write zip archives with.
add_subdirectory(third_party/miniz)
add_subdirectory(src)
add_subdirectory(host)

# `cmake --install <build> --component MirantePages`, then `cpack` in the
# build folder.
mp_add_install(mirantepages mirantepages-host)
mp_add_package()

add_subdirectory(tests)
