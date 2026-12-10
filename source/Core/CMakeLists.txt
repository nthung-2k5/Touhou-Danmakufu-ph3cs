add_library(DnhCore STATIC
    Log.cpp
    Path.cpp
)

target_sources(DnhCore PUBLIC
    include/Core/Containers.hpp
    include/Core/DisplayScaling.hpp
    include/Core/Exception.hpp
    include/Core/Functional.hpp
    include/Core/IO.hpp
    include/Core/Log.hpp
    include/Core/Macros.hpp
    include/Core/Math.hpp
    include/Core/Memory.hpp
    include/Core/Path.hpp
    include/Core/Ranges.hpp
    include/Core/Singleton.hpp
    include/Core/Std.hpp
    include/Core/Steering.hpp
    include/Core/Stream.hpp
    include/Core/Sync.hpp
    include/Core/Thread.hpp
    include/Core/Time.hpp
    include/Core/Types.hpp
    include/Core/Unicode.hpp
    include/Core/VLArray.hpp
)

dnh_precompiled_headers(DnhCore OWN)
target_include_directories(DnhCore PUBLIC include PRIVATE include/Core)

target_link_libraries(DnhCore PUBLIC quill::quill SDL3::SDL3 SDL3pp glm::glm-header-only)
# glm/gtx/* (euler_angles, etc.) are opt-in experimental headers.
target_compile_definitions(DnhCore PUBLIC GLM_ENABLE_EXPERIMENTAL)

target_optimize_binary(DnhCore)