add_library(DnhInput STATIC danmakufu/input/Input.cpp)

target_link_libraries(DnhInput PUBLIC DnhCore)

target_optimize_binary(DnhInput)
dnh_precompiled_headers(DnhInput)
