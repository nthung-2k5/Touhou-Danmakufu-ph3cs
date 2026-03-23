add_library(DnhConfiguration OBJECT
    DnhConfiguration.cpp
    RecordBuffer.cpp
)

find_package(Corrade REQUIRED Utility)
find_package(SDL3 CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)

target_include_directories(DnhConfiguration PUBLIC include PRIVATE include/Configuration)

target_link_libraries(DnhConfiguration PUBLIC DnhUtil DnhInput PRIVATE SDL3::SDL3 Corrade::Utility tomlplusplus::tomlplusplus)
target_optimize_binary(DnhConfiguration)