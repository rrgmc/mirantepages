# The item kinds, with one subfolder per kind, and their views.
mp_add_library(mp_kinds LIBS mp_core mp_web mp_plugins Qt6::Widgets Qt6::WebChannel)

# The plugins' API script, served to plugin pages as /_mirante/api.js and
# opened as :/plugin-api/api.js. See docs/research/plugin-system.md#apijs.
qt_add_resources(mp_kinds plugin_api
    PREFIX /plugin-api
    BASE "${PROJECT_SOURCE_DIR}/resources/plugin-api"
    FILES "${PROJECT_SOURCE_DIR}/resources/plugin-api/api.js")
