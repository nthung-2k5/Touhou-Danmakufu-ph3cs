add_library(DnhInput STATIC Input.cpp)

target_include_directories(DnhInput PUBLIC include PRIVATE include/Input)

target_link_libraries(DnhInput PUBLIC DnhCore)

target_optimize_binary(DnhInput)
dnh_precompiled_headers(DnhInput)
