add_library(DnhConfiguration OBJECT
    DnhConfiguration.cpp
    RecordBuffer.cpp
)

find_package(tomlplusplus CONFIG REQUIRED)

target_include_directories(DnhConfiguration PUBLIC include PRIVATE include/Configuration)

target_link_libraries(DnhConfiguration PUBLIC DnhCore DnhInput PRIVATE tomlplusplus::tomlplusplus)
target_optimize_binary(DnhConfiguration)