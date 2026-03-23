find_package(SDL3 CONFIG REQUIRED)

add_library(DnhInput OBJECT Input.cpp)

target_include_directories(DnhInput PUBLIC include PRIVATE include/Input)

find_package(Corrade REQUIRED Utility)
target_link_libraries(DnhInput PUBLIC DnhUtil SDL3::SDL3 Corrade::Utility)

target_optimize_binary(DnhInput)
