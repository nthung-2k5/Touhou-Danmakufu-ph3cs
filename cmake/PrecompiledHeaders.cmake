# The engine's precompiled header: Core/Std.hpp, Core/Containers.hpp, Core/Ranges.hpp and SDL3pp, used by most files.
# Engine files rely on it for them and do not include them; the rarer Core headers they include themselves. Coral keeps
# its own.

# dnh_precompiled_headers(<target> [OWN | REUSE_FROM <other>])
# A precompiled header can be shared only by targets compiled with the same definitions and flags. By default <target> reuses
# DnhCore's; OWN builds its own (for a target with definitions of its own), REUSE_FROM shares that of another target.
function(dnh_precompiled_headers target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "OWN" "REUSE_FROM" "")
    if(arg_OWN)
        set(core "${PROJECT_SOURCE_DIR}/source/Core/include/Core")
        target_precompile_headers(${target} PRIVATE
            "${core}/Std.hpp" "${core}/Containers.hpp" "${core}/Ranges.hpp" <SDL3pp/SDL3pp.h>)
    elseif(arg_REUSE_FROM)
        target_precompile_headers(${target} REUSE_FROM ${arg_REUSE_FROM})
    else()
        target_precompile_headers(${target} REUSE_FROM DnhCore)
    endif()
endfunction()
