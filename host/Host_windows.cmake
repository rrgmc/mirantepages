# qt_standard_project_setup() builds every executable, the app's included, in
# the top build folder, since Windows has no RPATH. See host/CMakeLists.txt.
set(_mp_host_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
