add_library(DnhUtil OBJECT MagnumMath.cpp)

find_package(SDL3 CONFIG REQUIRED)

target_precompile_headers(DnhUtil INTERFACE include/Util/Std.hpp)
target_include_directories(DnhUtil PUBLIC include PRIVATE include/Util)

target_link_libraries(DnhUtil INTERFACE SDL3::SDL3)
target_optimize_binary(DnhUtil)