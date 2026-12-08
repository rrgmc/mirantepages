# Adapted from mirante-core src/module_api/cmake/MiranteTargets.cmake, its GCC
# and Clang part.
#
# Compiler options on macOS and Linux, which build with Clang or GCC. See
# MpTargets.cmake.

function(_mp_warning_options target)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(MP_WERROR)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
endfunction()

# QSKIP and other Qt Test macros are variadic. Called with one argument, they
# trip this pedantic Clang warning in C++17. GCC has no such warning.
function(_mp_test_options target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE -Wno-gnu-zero-variadic-macro-arguments)
    endif()
endfunction()
