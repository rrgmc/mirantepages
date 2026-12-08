# Adapted from mirante-core src/module_api/cmake/MiranteTargets.cmake.
#
# Helpers for Mirante Pages' libraries and tests.

# mp_set_warnings(<target>)
#
# Applies the project's warning flags to a target. MP_WERROR makes them errors.
function(mp_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        if(MP_WERROR)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(MP_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# Makes AUTOMOC run again for <target> when its list of sources changes.
#
# With Ninja, the moc step of a target depends only on moc, uic and the files
# that its last run scanned. A header added later, for example by a merge, is
# not among them, so moc skips it and the link fails on the missing
# metaObject(), qt_metacast() and qt_metacall(). AUTOGEN_TARGET_DEPENDS does
# not help, since Ninja gets those files only as order-only inputs. So when
# the sources differ from the ones of the last configure, this removes the
# stamp file of the moc step, and Ninja runs it again.
function(mp_autogen_tracks_sources target)
    get_target_property(sources ${target} SOURCES)
    list(SORT sources)
    set(list_file "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/${target}_autogen_sources.txt")
    set(previous "")
    if(EXISTS "${list_file}")
        file(READ "${list_file}" previous)
    endif()
    if(NOT previous STREQUAL "${sources}")
        file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/${target}_autogen/timestamp")
        file(WRITE "${list_file}" "${sources}")
    endif()
endfunction()

# mp_precompile_headers(<target> [REUSE_FROM <other target>])
#
# Compiles <target> with cmake/MpPrecompiled.h precompiled, unless MP_PCH is
# off. With REUSE_FROM, <target> uses the precompiled header of <other target>
# instead of making its own. Both must then have the same compile definitions
# and options, as the tests of one folder have.
function(mp_precompile_headers target)
    if(NOT MP_PCH)
        return()
    endif()
    cmake_parse_arguments(ARG "" "REUSE_FROM" "" ${ARGN})
    if(ARG_REUSE_FROM)
        target_precompile_headers(${target} REUSE_FROM ${ARG_REUSE_FROM})
    else()
        target_precompile_headers(${target} PRIVATE "${PROJECT_SOURCE_DIR}/cmake/MpPrecompiled.h")
    endif()
endfunction()

# The system this build is for, as the names of platform files spell it.
if(WIN32)
    set(MP_SYSTEM windows)
elseif(APPLE)
    set(MP_SYSTEM macos)
else()
    set(MP_SYSTEM linux)
endif()

# mp_select_system_files(<list variable>)
#
# Removes from the list the files of other systems. A file whose name ends in
# the systems it is for, such as AppLauncher_windows.cpp,
# BinaryStdio_macos_linux.cpp or tst_app_launcher_macos.cpp, stays only on
# those systems. Code and tests only some systems compile live in such files,
# never under #ifdef in a shared file, so CI's platforms rules can see them
# (decision 0033).
function(mp_select_system_files list_variable)
    set(selected)
    foreach(file IN LISTS ${list_variable})
        get_filename_component(stem "${file}" NAME_WE)
        if(stem MATCHES "_((windows|macos|linux)(_(windows|macos|linux))*)$")
            string(REPLACE "_" ";" systems "${CMAKE_MATCH_1}")
            if(NOT MP_SYSTEM IN_LIST systems)
                continue()
            endif()
        endif()
        list(APPEND selected "${file}")
    endforeach()
    set(${list_variable} "${selected}" PARENT_SCOPE)
endfunction()

# mp_add_library(<name> LIBS <targets...> [EXCLUDE <subfolder>])
#
# Builds a static library from every .cpp and .h file in the current folder
# and its subfolders. Files are found by globbing, so adding a file needs no
# change here. Objective-C++ files (.mm) are left out; the folder adds them.
# EXCLUDE leaves out a subfolder that is a library of its own. See Mirante's
# decision 0017, parallel tasks with fixed interfaces.
# Files of other systems are left out (mp_select_system_files).
function(mp_add_library name)
    cmake_parse_arguments(ARG "" "EXCLUDE" "LIBS" ${ARGN})
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
    if(ARG_EXCLUDE)
        list(FILTER sources EXCLUDE REGEX "^${CMAKE_CURRENT_SOURCE_DIR}/${ARG_EXCLUDE}/")
    endif()
    mp_select_system_files(sources)
    add_library(${name} STATIC ${sources})
    target_include_directories(${name} PUBLIC
        "${PROJECT_SOURCE_DIR}/src"
        "${PROJECT_BINARY_DIR}/generated")
    target_link_libraries(${name} PUBLIC ${ARG_LIBS})
    mp_set_warnings(${name})
    mp_precompile_headers(${name})
    mp_autogen_tracks_sources(${name})
endfunction()

# mp_add_test(<name> SOURCES <files...> LIBS <targets...> [PCH_FROM <test>])
#
# Adds one Qt Test executable as a CTest test. Tests run with the offscreen
# platform, so they need no display and open no windows, also when started by
# hand. With PCH_FROM, the test uses the precompiled header of that test, which
# must link the same libraries; otherwise it makes its own.
#
# Every test gets the absolute paths of the sample workspace, of the test
# data and of the extension's sources, so no test depends on __FILE__, which ccache can change. Tests only
# read these folders.
function(mp_add_test name)
    cmake_parse_arguments(ARG "" "PCH_FROM" "SOURCES;LIBS" ${ARGN})
    # Every test links the same support files, such as OffscreenByDefault.cpp,
    # so they are compiled once. Those of other systems are left out.
    if(NOT TARGET mp_test_support)
        file(GLOB support_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/support/*.cpp")
        mp_select_system_files(support_sources)
        add_library(mp_test_support OBJECT ${support_sources})
        target_link_libraries(mp_test_support PRIVATE Qt6::Core)
        mp_set_warnings(mp_test_support)
    endif()
    add_executable(${name} ${ARG_SOURCES} $<TARGET_OBJECTS:mp_test_support>)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARG_LIBS})
    target_compile_definitions(${name} PRIVATE
        MP_SAMPLE_DIR="${PROJECT_SOURCE_DIR}/resources/sample"
        MP_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data"
        MP_EXTENSION_DIR="${PROJECT_SOURCE_DIR}/extension")
    mp_set_warnings(${name})
    # QSKIP and other Qt Test macros are variadic. Called with one argument,
    # they trip this pedantic Clang warning in C++17.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${name} PRIVATE -Wno-gnu-zero-variadic-macro-arguments)
    endif()
    if(ARG_PCH_FROM)
        mp_precompile_headers(${name} REUSE_FROM ${ARG_PCH_FROM})
    else()
        mp_precompile_headers(${name})
    endif()
    add_test(NAME ${name} COMMAND ${name})
    # On Windows, without a console, Qt Test writes its report to the
    # debugger instead of standard output, so CTest would show nothing of a
    # failed test. QT_FORCE_STDERR_LOGGING makes it write to the output.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1")
endfunction()

# mp_add_tests(<folder> LIBS <targets...>)
#
# Adds every tst_*.cpp file in <folder> as its own test, named
# <folder>_tst_<name>. They link the same libraries, so they share the first
# test's precompiled header. A folder without tests adds nothing.
function(mp_add_tests folder)
    cmake_parse_arguments(ARG "" "" "LIBS" ${ARGN})
    file(GLOB tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/tst_*.cpp")
    mp_select_system_files(tests)
    list(SORT tests)
    set(pch_from "")
    foreach(test_source IN LISTS tests)
        get_filename_component(test_name "${test_source}" NAME_WE)
        if(pch_from)
            mp_add_test("${folder}_${test_name}" SOURCES "${test_source}" LIBS ${ARG_LIBS}
                PCH_FROM ${pch_from})
        else()
            mp_add_test("${folder}_${test_name}" SOURCES "${test_source}" LIBS ${ARG_LIBS})
            set(pch_from "${folder}_${test_name}")
        endif()
    endforeach()
endfunction()
