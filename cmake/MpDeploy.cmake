# Adapted from mirante-core cmake/MiranteDeploy.cmake.
#
# The bin folder: a copy of the app and its native messaging host that runs on
# its own. What each system copies is in MpDeploy_<system>.cmake, which this
# file includes.

# mp_add_bin_folder(<app target> HOST <host target>)
#
# After each build that changes the app or the host, copies both to
# <build>/bin and copies the Qt libraries, plugins and Qt WebEngine files they
# need next to them. The copies in bin then start without Qt's bin folder on
# PATH, which matters most for the host: Chrome starts it with Chrome's own
# environment. Windows uses windeployqt, macOS copies the bundle and runs
# macdeployqt, and Linux copies only the executables; see
# MpDeploy_<system>.cmake.
#
# It runs as its own target, after the app and the host are linked, so a build
# that changes only the host still refreshes the copy in bin.
function(mp_add_bin_folder target)
    cmake_parse_arguments(ARG "" "HOST" "" ${ARGN})
    if(NOT ARG_HOST)
        message(FATAL_ERROR "mp_add_bin_folder needs HOST <host target>.")
    endif()
    set(bin_dir "${CMAKE_BINARY_DIR}/bin")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-bin-folder.stamp")
    # Sets commands, or leaves it empty when the system's deploy tool is
    # missing, in MpDeploy_<system>.cmake.
    _mp_bin_folder_commands(${target} ${ARG_HOST} "${bin_dir}")
    if(NOT commands)
        return()
    endif()

    add_custom_command(OUTPUT "${stamp}"
        ${commands}
        COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
        DEPENDS ${target} ${ARG_HOST} "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${ARG_HOST}>"
        COMMENT "Deploying ${target} and ${ARG_HOST} to ${bin_dir}"
        VERBATIM)
    add_custom_target(${target}_bin_folder ALL DEPENDS "${stamp}")
endfunction()

mp_include_system_files(MpDeploy)
