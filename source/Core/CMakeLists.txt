add_library(DnhCore STATIC
    Log.cpp
    Path.cpp
)

target_sources(DnhCore PUBLIC
    include/Core/DisplayScaling.hpp
    include/Core/Exception.hpp
    include/Core/IO.hpp
    include/Core/Log.hpp
    include/Core/Math.hpp
    include/Core/Memory.hpp
    include/Core/MouseSteering.hpp
    include/Core/Path.hpp
    include/Core/Std.hpp
    include/Core/Stream.hpp
    include/Core/Thread.hpp
    include/Core/Types.hpp
    include/Core/Unicode.hpp
    include/Core/VLArray.hpp
)

target_precompile_headers(DnhCore PUBLIC include/Core/Std.hpp <SDL3pp/SDL3pp.h>)
target_include_directories(DnhCore PUBLIC include PRIVATE include/Core)

target_link_libraries(DnhCore PUBLIC quill::quill SDL3::SDL3 SDL3pp glm::glm-header-only)
# glm/gtx/* (euler_angles, etc.) are opt-in experimental headers.
target_compile_definitions(DnhCore PUBLIC GLM_ENABLE_EXPERIMENTAL)

target_optimize_binary(DnhCore)