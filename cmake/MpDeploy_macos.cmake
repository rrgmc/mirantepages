# Adapted from mirante-core cmake/MiranteDeploy.cmake, its macOS part.
#
# The bin folder on macOS: the app bundle, with the host inside it, made
# self-contained with macdeployqt. It is not signed yet. See MpDeploy.cmake.

# Sets commands in the caller's scope, or leaves it empty without macdeployqt.
macro(_mp_bin_folder_commands target host bin_dir)
    set(commands)
    if(NOT TARGET Qt6::macdeployqt)
        message(WARNING "macdeployqt was not found, so ${bin_dir} is not made.")
    else()
        # The bundle folder is two levels above the executable. The host is
        # built inside it, in Contents/MacOS.
        set(bundle_dir "$<TARGET_FILE_DIR:${target}>/../..")
        set(bundle_name "$<TARGET_FILE_NAME:${target}>.app")
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bin_dir}/${bundle_name}"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${bundle_dir}" "${bin_dir}/${bundle_name}"
            COMMAND Qt6::macdeployqt "${bin_dir}/${bundle_name}" -verbose=0
                "-executable=${bin_dir}/${bundle_name}/Contents/MacOS/$<TARGET_FILE_NAME:${host}>")
    endif()
endmacro()
