# miniz 3.1.2, https://github.com/richgel999/miniz, MIT licensed (LICENSE).
# The amalgamated miniz.c and miniz.h of its release, unchanged. Plugins
# read and write zip archives in memory with it. See
# docs/decisions/0076-miniz-and-qtkeychain.md. VERSION.txt names the
# release; a file named VERSION here would hide the C++ header <version> on
# file systems that ignore case, since this folder is an include path.
add_library(mp_miniz STATIC miniz.c)
# SYSTEM, so code that includes miniz.h gets no warnings from it.
target_include_directories(mp_miniz SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Archives are read from and written to memory only.
target_compile_definitions(mp_miniz PUBLIC MINIZ_NO_STDIO)
set_target_properties(mp_miniz PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
# Vendored code: no warnings of ours. A generator expression, since
# CMake files test no compiler or system with if().
target_compile_options(mp_miniz PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)
