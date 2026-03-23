add_executable(DnhConfig
    Application.cpp
    MainWindow.cpp
)

set_target_properties(DnhConfig PROPERTIES
    OUTPUT_NAME "config"
)

target_compile_definitions(DnhConfig PRIVATE
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_link_libraries(DnhConfig PRIVATE
    DnhMain
    DnhWindow
    DnhUtil
    DnhConfiguration
    DnhInput)
target_optimize_binary(DnhConfig)