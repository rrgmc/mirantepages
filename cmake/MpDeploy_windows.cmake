# Adapted from mirante-core cmake/MiranteDeploy.cmake, its Windows part.
#
# The bin folder on Windows: windeployqt, for both executables. The Visual C++
# runtime is not copied; Windows machines usually have it installed. See
# MpDeploy.cmake.

# Sets commands in the caller's scope, or leaves it empty without windeployqt.
macro(_mp_bin_folder_commands target host bin_dir)
    set(commands)
    if(NOT TARGET Qt6::windeployqt)
        message(WARNING "windeployqt was not found, so ${bin_dir} is not made.")
    else()
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${bin_dir}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${host}>" "${bin_dir}"
            COMMAND Qt6::windeployqt --no-compiler-runtime --verbose 0
                "${bin_dir}/$<TARGET_FILE_NAME:${target}>"
                "${bin_dir}/$<TARGET_FILE_NAME:${host}>")
    endif()
endmacro()
