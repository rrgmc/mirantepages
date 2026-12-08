# Adapted from mirante-core cmake/MiranteDeploy.cmake.
#
# The bin folder: a copy of the app and its native messaging host that runs on
# its own.

# mp_add_bin_folder(<app target> HOST <host target>)
#
# After each build that changes the app or the host, copies both to
# <build>/bin and copies the Qt libraries, plugins and Qt WebEngine files they
# need next to them. The copies in bin then start without Qt's bin folder on
# PATH, which matters most for the host: Chrome starts it with Chrome's own
# environment.
#
# - Windows: windeployqt, for both executables. The Visual C++ runtime is not
#   copied; Windows machines usually have it installed.
# - macOS: the app bundle, with the host inside it, made self-contained with
#   macdeployqt. It is not signed yet.
# - Linux: only the executables. They find Qt through their RPATH, so they run
#   on the machine that built them. Linux builds are not packaged yet.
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
    set(commands)

    if(WIN32)
        if(NOT TARGET Qt6::windeployqt)
            message(WARNING "windeployqt was not found, so ${bin_dir} is not made.")
            return()
        endif()
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${bin_dir}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${ARG_HOST}>" "${bin_dir}"
            COMMAND Qt6::windeployqt --no-compiler-runtime --verbose 0
                "${bin_dir}/$<TARGET_FILE_NAME:${target}>"
                "${bin_dir}/$<TARGET_FILE_NAME:${ARG_HOST}>")
    elseif(APPLE)
        if(NOT TARGET Qt6::macdeployqt)
            message(WARNING "macdeployqt was not found, so ${bin_dir} is not made.")
            return()
        endif()
        # The bundle folder is two levels above the executable. The host is
        # built inside it, in Contents/MacOS.
        set(bundle_dir "$<TARGET_FILE_DIR:${target}>/../..")
        set(bundle_name "$<TARGET_FILE_NAME:${target}>.app")
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bin_dir}/${bundle_name}"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${bundle_dir}" "${bin_dir}/${bundle_name}"
            COMMAND Qt6::macdeployqt "${bin_dir}/${bundle_name}" -verbose=0
                "-executable=${bin_dir}/${bundle_name}/Contents/MacOS/$<TARGET_FILE_NAME:${ARG_HOST}>")
    else()
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${bin_dir}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${ARG_HOST}>" "${bin_dir}")
    endif()

    add_custom_command(OUTPUT "${stamp}"
        ${commands}
        COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
        DEPENDS ${target} ${ARG_HOST} "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${ARG_HOST}>"
        COMMENT "Deploying ${target} and ${ARG_HOST} to ${bin_dir}"
        VERBATIM)
    add_custom_target(${target}_bin_folder ALL DEPENDS "${stamp}")
endfunction()
