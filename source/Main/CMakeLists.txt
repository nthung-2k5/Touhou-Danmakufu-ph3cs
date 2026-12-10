# Objects, not an archive: main.cpp holds the entry point and the values the NVIDIA and AMD drivers look for among the
# executable's exports, so it must be linked into each executable as it is.
add_library(DnhMain OBJECT main.cpp)

target_include_directories(DnhMain PUBLIC include PRIVATE include/Main)

target_link_libraries(DnhMain PUBLIC DnhCore)
target_optimize_binary(DnhMain)
dnh_precompiled_headers(DnhMain)
