add_library(DnhCore INTERFACE)

find_package(SDL3 CONFIG REQUIRED)
find_package(Corrade REQUIRED Utility)

target_precompile_headers(DnhCore INTERFACE include/Core/Std.hpp <SDL3/SDL.h>)
target_include_directories(DnhCore INTERFACE include)

target_link_libraries(DnhCore INTERFACE Corrade::Utility SDL3::SDL3)

target_optimize_binary(DnhCore)