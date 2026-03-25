add_library(DnhMain OBJECT main.cpp)

find_package(SDL3 CONFIG REQUIRED)

target_include_directories(DnhMain PUBLIC include PRIVATE include/Main)

target_link_libraries(DnhMain PUBLIC SDL3::SDL3 DnhUtil)
target_optimize_binary(DnhMain)