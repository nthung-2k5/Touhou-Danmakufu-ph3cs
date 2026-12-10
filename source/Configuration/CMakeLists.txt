add_library(DnhConfiguration STATIC
    DnhConfiguration.cpp
    RecordBuffer.cpp
)

target_include_directories(DnhConfiguration PUBLIC include PRIVATE include/Configuration)

target_link_libraries(DnhConfiguration PUBLIC DnhCore PRIVATE tomlplusplus::tomlplusplus)
target_optimize_binary(DnhConfiguration)
dnh_precompiled_headers(DnhConfiguration)
