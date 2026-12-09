# The widgets: the look, the sidebar, the tab bars and the main window.
# shared::update_check comes from personal-ai-shared (cmake/MpDependencies.cmake).
mp_add_library(mp_ui LIBS mp_kinds mp_bridge mp_platform Qt6::Widgets Qt6::Svg shared::update_check)

# The line icons, opened as :/icons/<name>.svg.
file(GLOB icon_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/icons/*.svg")
if(icon_files)
    qt_add_resources(mp_ui icons
        PREFIX /icons
        BASE "${PROJECT_SOURCE_DIR}/resources/icons"
        FILES ${icon_files})
endif()

# The brand logos of BrandIcons, opened as :/brands/simple-icons.json.
qt_add_resources(mp_ui brands
    PREFIX /brands
    BASE "${PROJECT_SOURCE_DIR}/resources/brands"
    FILES "${PROJECT_SOURCE_DIR}/resources/brands/simple-icons.json")
