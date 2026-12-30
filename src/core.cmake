add_library(DnhCore STATIC
    danmakufu/core/Log.cpp
    danmakufu/core/Path.cpp
)

target_sources(DnhCore PUBLIC
    danmakufu/core/Containers.hpp
    danmakufu/core/DisplayScaling.hpp
    danmakufu/core/Exception.hpp
    danmakufu/core/Functional.hpp
    danmakufu/core/IO.hpp
    danmakufu/core/Log.hpp
    danmakufu/core/Macros.hpp
    danmakufu/core/Math.hpp
    danmakufu/core/Memory.hpp
    danmakufu/core/Path.hpp
    danmakufu/core/Ranges.hpp
    danmakufu/core/Singleton.hpp
    danmakufu/core/Std.hpp
    danmakufu/core/Steering.hpp
    danmakufu/core/Stream.hpp
    danmakufu/core/Sync.hpp
    danmakufu/core/Thread.hpp
    danmakufu/core/Time.hpp
    danmakufu/core/Types.hpp
    danmakufu/core/Unicode.hpp
    danmakufu/core/VLArray.hpp
)

dnh_precompiled_headers(DnhCore OWN)
target_include_directories(DnhCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}") # src/: every include of ours starts at danmakufu/

target_link_libraries(DnhCore PUBLIC quill::quill SDL3::SDL3 SDL3pp glm::glm-header-only)
# glm/gtx/* (euler_angles, etc.) are opt-in experimental headers.
target_compile_definitions(DnhCore PUBLIC GLM_ENABLE_EXPERIMENTAL)

target_optimize_binary(DnhCore)
