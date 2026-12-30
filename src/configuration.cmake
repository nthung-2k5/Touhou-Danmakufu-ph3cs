add_library(DnhConfiguration STATIC
    danmakufu/configuration/DnhConfiguration.cpp
    danmakufu/configuration/RecordBuffer.cpp
)

target_link_libraries(DnhConfiguration PUBLIC DnhCore PRIVATE tomlplusplus::tomlplusplus)
target_optimize_binary(DnhConfiguration)
dnh_precompiled_headers(DnhConfiguration)
