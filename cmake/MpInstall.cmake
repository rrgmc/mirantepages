# Adapted from mirante-core cmake/MiranteInstall.cmake.
#
# The install and the packages. See
# docs/decisions/0030-packages-from-cmake-install-and-cpack.md and the install
# layout in docs/plans/m5-finishing-and-release.md#install-layout.

set(MP_EXTENSION_DIST "${PROJECT_SOURCE_DIR}/extension/dist" CACHE PATH
    "The built Chrome extension that the install copies. A relative path is relative to the source folder")
if(APPLE)
    set(MP_MACOS_DISTRIBUTION_IDENTITY "" CACHE STRING
        "macOS: the certificate that signs the installed app, with the hardened runtime. Empty signs ad hoc")
endif()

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

    if(APPLE)
        set(app_dir .)
        set(bin_dir bin)
        set(bundle "${app_name}.app")
        set(host_dir "${bundle}/Contents/MacOS")
        set(extension_dir "${bundle}/Contents/Resources/extension")
        # The host links Qt's frameworks from the bundle's Frameworks folder,
        # as the app does, and not from the Qt it was built with.
        set_target_properties(${host} PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
    elseif(WIN32)
        set(app_dir .)
        set(bin_dir bin)
        set(host_dir bin)
        set(extension_dir extension)
    else()
        # The app with its Qt in /opt/mirantepages, and the files the desktop
        # needs under /usr and /etc, as Mirante's decision 0099 has it.
        set(app_dir opt/mirantepages)
        set(bin_dir "${app_dir}/bin")
        set(host_dir "${app_dir}/bin")
        set(extension_dir "${app_dir}/extension")
    endif()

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
    # executable. On macOS, macdeployqt works in the install prefix, and the
    # paths are relative to it. The Visual C++ runtime comes from
    # InstallRequiredSystemLibraries below. Qt Widgets on Direct3D 11 needs
    # neither the shader compilers nor the software OpenGL.
    if(APPLE)
        set(deploy_executable "${bundle}")
        set(deploy_host "${host_dir}/$<TARGET_FILE_NAME:${host}>")
        set(deploy_options "")
    else()
        set(deploy_executable "$<TARGET_FILE:${app}>")
        set(deploy_host "$<TARGET_FILE:${host}>")
        set(deploy_options "    GENERATE_QT_CONF\n")
        if(WIN32)
            string(APPEND deploy_options "    DEPLOY_TOOL_OPTIONS --no-compiler-runtime --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw\n")
        endif()
    endif()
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

    # Qt's deploy script copies into the install prefix. On Linux the app's
    # folder is below it, so the prefix points there while the script runs.
    # Qt WebEngine's part of the script adds DESTDIR twice, which CPack sets
    # for the .deb, so DESTDIR goes into the prefix for that time.
    if(NOT app_dir STREQUAL ".")
        install(CODE "
            set(mp_install_prefix \"\${CMAKE_INSTALL_PREFIX}\")
            set(mp_destdir \"\$ENV{DESTDIR}\")
            set(CMAKE_INSTALL_PREFIX \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${app_dir}\")
            set(ENV{DESTDIR} \"\")
        " COMPONENT MirantePages)
    endif()
    install(SCRIPT "${deploy_script}" COMPONENT MirantePages)
    if(NOT app_dir STREQUAL ".")
        # Qt's NMEA positioning plugin needs Qt Serial Port, which the
        # downloaded Qt lacks, so dpkg-shlibdeps refuses the package. Mirante
        # Pages uses no positioning, so the plugin is left out.
        install(CODE "
            file(REMOVE \"\${CMAKE_INSTALL_PREFIX}/plugins/position/libqtposition_nmea.so\")
            set(ENV{DESTDIR} \"\${mp_destdir}\")
            set(CMAKE_INSTALL_PREFIX \"\${mp_install_prefix}\")
        " COMPONENT MirantePages)
    endif()

    if(WIN32)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION bin)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT MirantePages)
        include(InstallRequiredSystemLibraries)
    elseif(NOT APPLE)
        install(FILES "${PROJECT_SOURCE_DIR}/resources/linux/mirantepages.desktop"
            DESTINATION usr/share/applications COMPONENT MirantePages)
        # The icons come from tools/make-icons.mjs (task icons). A tree
        # without them still configures; check-package.py then names each
        # missing one.
        foreach(size 16 24 32 48 64 128 256 512)
            set(icon "${PROJECT_SOURCE_DIR}/resources/app/icons/mirantepages-${size}.png")
            if(EXISTS "${icon}")
                install(FILES "${icon}" DESTINATION "usr/share/icons/hicolor/${size}x${size}/apps"
                    RENAME mirantepages.png COMPONENT MirantePages)
            endif()
        endforeach()
        install(FILES "${PROJECT_SOURCE_DIR}/resources/linux/apparmor-mirantepages"
            DESTINATION etc/apparmor.d RENAME mirantepages COMPONENT MirantePages)
        install(CODE "
            file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/usr/bin\")
            file(CREATE_LINK ../../${app_dir}/bin/mirantepages
                \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/usr/bin/mirantepages\" SYMBOLIC)
        " COMPONENT MirantePages)
    endif()

    # macdeployqt leaves the bundle's binaries unsigned, and macOS on Apple
    # silicon does not start unsigned code. This comes last, since a file added
    # after it would break the signature. See Mirante's decision 0101.
    if(APPLE)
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
    endif()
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

    if(WIN32)
        set(CPACK_GENERATOR NSIS)
        set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-win64")
        set(CPACK_NSIS_PACKAGE_NAME "Mirante Pages")
        set(CPACK_NSIS_DISPLAY_NAME "Mirante Pages")
        set(CPACK_NSIS_INSTALLED_ICON_NAME [=[bin\mirantepages.exe]=])
        set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
        set(CPACK_NSIS_URL_INFO_ABOUT "${PROJECT_HOMEPAGE_URL}")
        set(CPACK_NSIS_CONTACT "realerangel@gmail.com")
        mp_add_nsis_finish_options()
    elseif(APPLE)
        set(CPACK_GENERATOR DragNDrop)
        set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-macos")
        set(CPACK_DMG_VOLUME_NAME "Mirante Pages")
        # No license agreement to accept before the image opens, as in the one
        # tools/package-macos.sh makes. Under CMake 3.21's policies, CPack
        # would add one from CPACK_RESOURCE_FILE_LICENSE.
        set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE OFF)
    else()
        set(CPACK_GENERATOR DEB)
        set(CPACK_PACKAGING_INSTALL_PREFIX /)
        # CPack stages the package in a folder of this name. The .deb itself
        # gets Debian's name, mirantepages_<version>_amd64.deb.
        set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-linux")
        set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
        set(CPACK_DEBIAN_PACKAGE_SECTION web)
        set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
        # dpkg-shlibdeps finds the bundled Qt libraries here, and leaves them
        # out of the dependencies.
        set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS "${CMAKE_BINARY_DIR}/_CPack_Packages/Linux/DEB/${CPACK_PACKAGE_FILE_NAME}/opt/mirantepages/lib")
        set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
            "${PROJECT_SOURCE_DIR}/resources/linux/postinst"
            "${PROJECT_SOURCE_DIR}/resources/linux/prerm")
        set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)
    endif()

    include(CPack)
endfunction()

# The setup's icons, and a "Run Mirante Pages" checkbox on its last page.
# CPack has no hook for finish page options, so they go in with the icon code,
# which comes right before the pages; CPack then ignores CPACK_NSIS_MUI_ICON.
# The setup runs elevated, so the checkbox starts the app through Explorer, as
# the signed-in user: the app registers the native messaging host in that
# user's HKCU. A macro, so the variables reach include(CPack) in the caller's
# scope.
macro(mp_add_nsis_finish_options)
    set(_mp_ico "${PROJECT_SOURCE_DIR}/resources/app/mirantepages.ico")
    set(_mp_nsis_icons "")
    # The icon comes from tools/make-icons.mjs (task icons). Without it the
    # setup keeps NSIS's own icon.
    if(EXISTS "${_mp_ico}")
        file(TO_NATIVE_PATH "${_mp_ico}" _mp_ico)
        set(_mp_nsis_icons "!define MUI_ICON \"${_mp_ico}\"\n!define MUI_UNICON \"${_mp_ico}\"\n")
    endif()
    set(_mp_nsis_run [=[
!define MUI_FINISHPAGE_RUN ""
!define MUI_FINISHPAGE_RUN_TEXT "Run Mirante Pages"
!define MUI_FINISHPAGE_RUN_FUNCTION MirantePagesRun
Function MirantePagesRun
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\bin\mirantepages.exe"'
FunctionEnd
]=])
    set(CPACK_NSIS_INSTALLER_MUI_ICON_CODE "${_mp_nsis_icons}${_mp_nsis_run}")
    # Pass the NSIS code above through unchanged; without this CPack strips its quotes.
    set(CPACK_VERBATIM_VARIABLES ON)
endmacro()
