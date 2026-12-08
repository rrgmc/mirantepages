# Adapted from mirante-core cmake/MiranteInstall.cmake, its macOS part.
#
# The install and the disk image on macOS. See MpInstall.cmake, which calls
# these macros from its functions, so the variables they set reach them.

set(MP_MACOS_DISTRIBUTION_IDENTITY "" CACHE STRING
    "macOS: the certificate that signs the installed app, with the hardened runtime. Empty signs ad hoc")

macro(_mp_install_layout app host app_name)
    set(app_dir .)
    set(bin_dir bin)
    set(bundle "${app_name}.app")
    set(host_dir "${bundle}/Contents/MacOS")
    set(extension_dir "${bundle}/Contents/Resources/extension")
    # The host links Qt's frameworks from the bundle's Frameworks folder,
    # as the app does, and not from the Qt it was built with.
    set_target_properties(${host} PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
endmacro()

# macdeployqt works in the install prefix, and the paths are relative to it.
macro(_mp_install_deploy_paths app host)
    set(deploy_executable "${bundle}")
    set(deploy_host "${host_dir}/$<TARGET_FILE_NAME:${host}>")
    set(deploy_options "")
endmacro()

macro(_mp_install_before_deploy)
endmacro()

macro(_mp_install_after_deploy)
endmacro()

# macdeployqt leaves the bundle's binaries unsigned, and macOS on Apple
# silicon does not start unsigned code. This comes last, since a file added
# after it would break the signature. See Mirante's decision 0101.
macro(_mp_install_system_files)
    set(identity "${MP_MACOS_DISTRIBUTION_IDENTITY}")
    if(NOT identity)
        set(identity -)
    endif()
    install(CODE "
        execute_process(
            COMMAND sh \"${PROJECT_SOURCE_DIR}/tools/sign-macos.sh\"
                \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${bundle}\"
                \"${identity}\"
                \"${PROJECT_SOURCE_DIR}/resources/macos/webengine.entitlements\"
            COMMAND_ERROR_IS_FATAL ANY)
    " COMPONENT MirantePages)
endmacro()

macro(_mp_package_system)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-macos")
    set(CPACK_DMG_VOLUME_NAME "Mirante Pages")
    # No license agreement to accept before the image opens, as in the one
    # tools/package-macos.sh makes. Under CMake 3.21's policies, CPack
    # would add one from CPACK_RESOURCE_FILE_LICENSE.
    set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE OFF)
endmacro()
