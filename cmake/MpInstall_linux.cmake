# Adapted from mirante-core cmake/MiranteInstall.cmake, its Linux part.
#
# The install and the .deb package on Linux. See MpInstall.cmake, which calls
# these macros from its functions, so the variables they set reach them.

# The app with its Qt in /opt/mirantepages, and the files the desktop needs
# under /usr and /etc, as Mirante's decision 0099 has it.
macro(_mp_install_layout app host app_name)
    set(app_dir opt/mirantepages)
    set(bin_dir "${app_dir}/bin")
    set(host_dir "${app_dir}/bin")
    set(extension_dir "${app_dir}/extension")
endmacro()

macro(_mp_install_deploy_paths app host)
    set(deploy_executable "$<TARGET_FILE:${app}>")
    set(deploy_host "$<TARGET_FILE:${host}>")
    set(deploy_options "    GENERATE_QT_CONF\n")
endmacro()

# Qt's deploy script copies into the install prefix. The app's folder is
# below it, so the prefix points there while the script runs. Qt WebEngine's
# part of the script adds DESTDIR twice, which CPack sets for the .deb, so
# DESTDIR goes into the prefix for that time.
macro(_mp_install_before_deploy)
    install(CODE "
        set(mp_install_prefix \"\${CMAKE_INSTALL_PREFIX}\")
        set(mp_destdir \"\$ENV{DESTDIR}\")
        set(CMAKE_INSTALL_PREFIX \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${app_dir}\")
        set(ENV{DESTDIR} \"\")
    " COMPONENT MirantePages)
endmacro()

# Qt's NMEA positioning plugin needs Qt Serial Port, which the downloaded Qt
# lacks, and its TIFF image plugin needs libtiff.so.5, which Ubuntu 24.04
# lacks, so dpkg-shlibdeps refuses the package. Mirante Pages uses no
# positioning and reads no TIFF images, so both plugins are left out. They are
# removed here because EXCLUDE_PLUGINS does nothing on Linux: see "Qt: the
# deploy script ignores EXCLUDE_PLUGINS on Linux" in docs/external-bugs.md.
macro(_mp_install_after_deploy)
    install(CODE "
        file(REMOVE \"\${CMAKE_INSTALL_PREFIX}/plugins/position/libqtposition_nmea.so\")
        file(REMOVE \"\${CMAKE_INSTALL_PREFIX}/plugins/imageformats/libqtiff.so\")
        set(ENV{DESTDIR} \"\${mp_destdir}\")
        set(CMAKE_INSTALL_PREFIX \"\${mp_install_prefix}\")
    " COMPONENT MirantePages)
endmacro()

macro(_mp_install_system_files)
    install(FILES "${PROJECT_SOURCE_DIR}/resources/linux/mirantepages.desktop"
        DESTINATION usr/share/applications COMPONENT MirantePages)
    # The icons come from tools/make-icons.mjs (task icons). A tree without
    # them still configures; check-package.py then names each missing one.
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
endmacro()

macro(_mp_package_system)
    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGING_INSTALL_PREFIX /)
    # CPack stages the package in a folder of this name. The .deb itself gets
    # Debian's name, mirantepages_<version>_amd64.deb.
    set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-linux")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION web)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    # QtKeychain opens libsecret at run time with QLibrary, so the app has no
    # link to it for dpkg-shlibdeps to find. Without it, secrets of plugins
    # have no key store on GNOME. CPack adds this to the shlibdeps list. See
    # docs/plans/m8-plugins-network.md#found-while-building.
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libsecret-1-0")
    # dpkg-shlibdeps finds the bundled Qt libraries here, and leaves them out
    # of the dependencies.
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS "${CMAKE_BINARY_DIR}/_CPack_Packages/Linux/DEB/${CPACK_PACKAGE_FILE_NAME}/opt/mirantepages/lib")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
        "${PROJECT_SOURCE_DIR}/resources/linux/postinst"
        "${PROJECT_SOURCE_DIR}/resources/linux/prerm")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION ON)
endmacro()
