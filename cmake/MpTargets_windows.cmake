# Adapted from mirante-core src/module_api/cmake/MiranteTargets.cmake, its MSVC
# part.
#
# Compiler options on Windows, which builds with MSVC. See MpTargets.cmake.

function(_mp_warning_options target)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    if(MP_WERROR)
        target_compile_options(${target} PRIVATE /WX)
    endif()
endfunction()

# Tests need nothing more.
function(_mp_test_options target)
endfunction()
