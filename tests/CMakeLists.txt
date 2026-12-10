# Adapted from mirante-core tests/CMakeLists.txt.
#
# Each tst_*.cpp file in a folder becomes one test, named <folder>_tst_<name>,
# linked to that folder's library.
mp_add_tests(core LIBS mp_core)
mp_add_tests(plugins LIBS mp_plugins)
mp_add_tests(web LIBS mp_web)
mp_add_tests(kinds LIBS mp_kinds)
mp_add_tests(host LIBS mp_host)
mp_add_tests(bridge LIBS mp_bridge)
mp_add_tests(platform LIBS mp_platform)
mp_add_tests(ui LIBS mp_ui)
