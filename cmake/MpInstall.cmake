# Adapted from mirante-core cmake/MiranteInstall.cmake.
#
# The install and the packages. See
# docs/decisions/0030-packages-from-cmake-install-and-cpack.md and the install
# layout in docs/plans/m5-finishing-and-release.md#install-layout. What
# differs between systems is in MpInstall_<system>.cmake, which this file
# includes: the layout, the deploy options, the system's own files and the
# package's generator.

set(MP_EXTENSION_DIST "${PROJECT_SOURCE_DIR}/extension/dist" CACHE PATH
    "The built Chrome extension that the install copies. A relative path is relative to the source folder")

# mp_add_install(<app> <host>)
#
# `cmake --install <build> --component MirantePages` makes a self-contained
# app: <app>, <host> beside it, the built Chrome extension and the license.
# Qt's deploy script copies the Qt libraries, plugins and Qt WebEngine. `cpack`
# in the build folder then makes the package, as mp_add_package() sets it up.
#
# Every rule here is in the component MirantePages, and the package holds only
# that component.
function(mp_add_install app host)
    get_filename_component(extension_dist "${MP_EXTENSION_DIST}" ABSOLUTE BASE_DIR "${PROJECT_SOURCE_DIR}")
    get_target_property(app_name ${app} OUTPUT_NAME)
    if(NOT app_name)
        set(app_name ${app})
    endif()

    # Sets app_dir, bin_dir, host_dir and extension_dir, and on macOS bundle.
    _mp_install_layout(${app} ${host} "${app_name}")

    # The extension is built by npm, outside CMake (`task extension`), so the
    # install stops first, with a clear message, when it is missing.
    install(CODE "
        if(NOT EXISTS \"${extension_dist}/manifest.json\")
            message(FATAL_ERROR \"The built Chrome extension is missing: ${extension_dist}/manifest.json. \"
                \"Run task extension, or npm ci and npm run build in extension/, then install again.\")
        endif()
    " COMPONENT MirantePages)

    # The app first: on macOS it copies the whole bundle from the build, with
    # the host the build put inside it. The host's own rule then installs it
    # again, with its install RPATH.
    install(TARGETS ${app}
        BUNDLE DESTINATION . COMPONENT MirantePages
        RUNTIME DESTINATION "${bin_dir}" COMPONENT MirantePages)
    install(TARGETS ${host}
        RUNTIME DESTINATION "${host_dir}" COMPONENT MirantePages)
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${app_dir}" COMPONENT MirantePages)
    # The built extension, where the app looks for it. See AppFolders.h.
    install(DIRECTORY "${extension_dist}/" DESTINATION "${extension_dir}" COMPONENT MirantePages)

    # qt_generate_deploy_app_script() deploys one executable, so the script
    # is written here, as Qt's own for an app, with the host as a second
    # executable. Sets deploy_executable, deploy_host and deploy_options.
    _mp_install_deploy_paths(${app} ${host})
    qt_generate_deploy_script(
        TARGET ${app}
        OUTPUT_SCRIPT deploy_script
        CONTENT "
qt_deploy_runtime_dependencies(
    EXECUTABLE \"${deploy_executable}\"
    ADDITIONAL_EXECUTABLES \"${deploy_host}\"
    NO_TRANSLATIONS
${deploy_options})
")

    _mp_install_before_deploy()
    install(SCRIPT "${deploy_script}" COMPONENT MirantePages)
    _mp_install_after_deploy()

    # The system's own files, and on macOS the signature, which comes last.
    _mp_install_system_files()
endfunction()

# mp_add_package()
#
# The package, made by `cpack` in the build folder: an NSIS setup on Windows,
# a disk image on macOS and a .deb package on Linux. The file names are
# mirantepages-X.Y.Z-win64.exe, mirantepages-X.Y.Z-macos.dmg and
# mirantepages_X.Y.Z_amd64.deb.
function(mp_add_package)
    set(CPACK_PACKAGE_NAME mirantepages)
    set(CPACK_PACKAGE_VENDOR "Rangel Reale")
    set(CPACK_PACKAGE_CONTACT "Rangel Reale <realerangel@gmail.com>")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
    set(CPACK_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "Mirante Pages")
    set(CPACK_PACKAGE_EXECUTABLES mirantepages "Mirante Pages")
    set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
    # The component MirantePages only, in one package.
    set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${PROJECT_NAME};MirantePages;/")

    # The generator and its settings.
    _mp_package_system()

    include(CPack)
endfunction()

mp_include_system_files(MpInstall)
