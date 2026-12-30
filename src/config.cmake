add_executable(DnhConfig WIN32
    danmakufu/apps/config/Application.cpp
    danmakufu/apps/config/MainWindow.cpp
)

set_target_properties(DnhConfig PROPERTIES
    OUTPUT_NAME "config"
)

target_link_libraries(DnhConfig PRIVATE
    DnhMain
    DnhWindowing
    DnhConfiguration
    DnhInput
)

target_optimize_binary(DnhConfig)
dnh_precompiled_headers(DnhConfig)
dnh_utf8_code_page(DnhConfig)
