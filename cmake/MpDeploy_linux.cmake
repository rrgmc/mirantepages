# Adapted from mirante-core cmake/MiranteDeploy.cmake, its Linux part.
#
# The bin folder on Linux: only the executables. They find Qt through their
# RPATH, so they run on the machine that built them. See MpDeploy.cmake.

# Sets commands in the caller's scope.
macro(_mp_bin_folder_commands target host bin_dir)
    set(commands
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${bin_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${host}>" "${bin_dir}")
endmacro()
