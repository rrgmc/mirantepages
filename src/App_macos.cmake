# The bundle's icon, identifier and version on macOS. See src/CMakeLists.txt.
set(bundle_icon "${PROJECT_SOURCE_DIR}/resources/app/mirantepages.icns")
set_source_files_properties("${bundle_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(mirantepages PRIVATE "${bundle_icon}")
set_target_properties(mirantepages PROPERTIES
    MACOSX_BUNDLE_ICON_FILE mirantepages.icns
    MACOSX_BUNDLE_GUI_IDENTIFIER com.rrgmc.mirantepages
    MACOSX_BUNDLE_BUNDLE_NAME "Mirante Pages"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_COPYRIGHT "Copyright (c) 2026 Rangel Reale"
    # Qt's template with the http and https schemes, so the app is offered
    # as a browser. See decision 0042.
    MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/resources/macos/Info.plist.in"
    # The bundle is "Mirante Pages.app", with that executable. See decision
    # 0030.
    OUTPUT_NAME "Mirante Pages")
