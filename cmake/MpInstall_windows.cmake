# Adapted from mirante-core cmake/MiranteInstall.cmake, its Windows part.
#
# The install and the NSIS setup on Windows. See MpInstall.cmake, which calls
# these macros from its functions, so the variables they set reach them.

macro(_mp_install_layout app host app_name)
    set(app_dir .)
    set(bin_dir bin)
    set(host_dir bin)
    set(extension_dir extension)
endmacro()

# The Visual C++ runtime comes from InstallRequiredSystemLibraries below. Qt
# Widgets on Direct3D 11 needs neither the shader compilers nor the software
# OpenGL.
macro(_mp_install_deploy_paths app host)
    set(deploy_executable "$<TARGET_FILE:${app}>")
    set(deploy_host "$<TARGET_FILE:${host}>")
    set(deploy_options "    GENERATE_QT_CONF\n")
    string(APPEND deploy_options "    DEPLOY_TOOL_OPTIONS --no-compiler-runtime --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw\n")
endmacro()

macro(_mp_install_before_deploy)
endmacro()

macro(_mp_install_after_deploy)
endmacro()

macro(_mp_install_system_files)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION bin)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT MirantePages)
    include(InstallRequiredSystemLibraries)
endmacro()

macro(_mp_package_system)
    set(CPACK_GENERATOR NSIS)
    set(CPACK_PACKAGE_FILE_NAME "mirantepages-${PROJECT_VERSION}-win64")
    set(CPACK_NSIS_PACKAGE_NAME "Mirante Pages")
    set(CPACK_NSIS_DISPLAY_NAME "Mirante Pages")
    set(CPACK_NSIS_INSTALLED_ICON_NAME [=[bin\mirantepages.exe]=])
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_URL_INFO_ABOUT "${PROJECT_HOMEPAGE_URL}")
    set(CPACK_NSIS_CONTACT "realerangel@gmail.com")
    mp_add_nsis_finish_options()
    mp_add_nsis_browser_registration()
    mp_add_nsis_close_running_app()
endmacro()

# Closes a running Mirante Pages before files are replaced or removed, as
# favdir's setup does, but first asks it to save and quit: it saves the open
# tabs, the window and a note's last typing only then. What is still running
# after that, and the extension's host, which Chrome starts, is ended.
# taskkill /F gives no chance to save, so it comes last.
#
# The uninstaller runs the app's --quit: it comes with the same version, so
# the app knows the option; the setup runs it before installing, through the
# old version's uninstaller. The setup itself only ends what is left, since an
# older app, such as 1.0.0, does not know --quit and would show an error.
# nsExec leaves taskkill's exit code on the stack, which $0 takes.
# See docs/decisions/0053-the-windows-setup-closes-the-running-app.md.
macro(mp_add_nsis_close_running_app)
    set(_mp_nsis_end_running [=[
Push $0
nsExec::Exec 'taskkill /F /IM mirantepages.exe'
Pop $0
nsExec::Exec 'taskkill /F /IM mirantepages-host.exe'
Pop $0
Pop $0
]=])
    set(CPACK_NSIS_EXTRA_PREINSTALL_COMMANDS "${_mp_nsis_end_running}")
    string(CONCAT CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS [=[
IfFileExists "$INSTDIR\bin\mirantepages.exe" 0 +2
  ExecWait '"$INSTDIR\bin\mirantepages.exe" --quit'
]=] "${_mp_nsis_end_running}" "${CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS}")
endmacro()

# Registers Mirante Pages as a browser for http and https links, so Windows'
# Default apps and link choosers offer it; the uninstaller removes it. The
# link comes after "--", so it cannot pass options. The 32-bit setup writes the 64-bit view of
# the registry, which Windows reads. See
# docs/decisions/0042-open-links-as-a-browser.md.
macro(mp_add_nsis_browser_registration)
    set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS [=[
SetRegView 64
WriteRegStr SHCTX "Software\Classes\MirantePages.URL" "" "Mirante Pages web address"
WriteRegStr SHCTX "Software\Classes\MirantePages.URL" "FriendlyTypeName" "Mirante Pages web address"
WriteRegStr SHCTX "Software\Classes\MirantePages.URL\DefaultIcon" "" "$INSTDIR\bin\mirantepages.exe,0"
WriteRegStr SHCTX "Software\Classes\MirantePages.URL\shell\open\command" "" '"$INSTDIR\bin\mirantepages.exe" -- "%1"'
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages" "" "Mirante Pages"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\DefaultIcon" "" "$INSTDIR\bin\mirantepages.exe,0"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\shell\open\command" "" '"$INSTDIR\bin\mirantepages.exe"'
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities" "ApplicationName" "Mirante Pages"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities" "ApplicationDescription" "Keeps web pages organised by work, and opens them as tabs"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities" "ApplicationIcon" "$INSTDIR\bin\mirantepages.exe,0"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities\StartMenu" "StartMenuInternet" "MirantePages"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities\URLAssociations" "http" "MirantePages.URL"
WriteRegStr SHCTX "Software\Clients\StartMenuInternet\MirantePages\Capabilities\URLAssociations" "https" "MirantePages.URL"
WriteRegStr SHCTX "Software\RegisteredApplications" "Mirante Pages" "Software\Clients\StartMenuInternet\MirantePages\Capabilities"
SetRegView lastused
System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
]=])
    set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS [=[
SetRegView 64
DeleteRegValue SHCTX "Software\RegisteredApplications" "Mirante Pages"
DeleteRegKey SHCTX "Software\Clients\StartMenuInternet\MirantePages"
DeleteRegKey SHCTX "Software\Classes\MirantePages.URL"
SetRegView lastused
System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
]=])
endmacro()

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
