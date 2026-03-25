add_library(DnhUtil INTERFACE)

find_package(SDL3 CONFIG REQUIRED)
find_package(Corrade REQUIRED Utility)

target_precompile_headers(DnhUtil INTERFACE include/Util/Std.hpp <SDL3/SDL.h>)
target_include_directories(DnhUtil INTERFACE include)

target_link_libraries(DnhUtil INTERFACE Corrade::Utility SDL3::SDL3)

target_optimize_binary(DnhUtil)