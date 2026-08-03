add_library(DnhCore STATIC
    Log.cpp
    MagnumMath.cpp
    Path.cpp)

find_package(SDL3 CONFIG REQUIRED)
find_package(quill CONFIG REQUIRED)

target_precompile_headers(DnhCore PUBLIC include/Core/Std.hpp <SDL3pp/SDL3pp.h>)
target_include_directories(DnhCore PUBLIC include PRIVATE include/Core include/Core/external)

target_link_libraries(DnhCore PUBLIC quill::quill SDL3::SDL3)

target_optimize_binary(DnhCore)