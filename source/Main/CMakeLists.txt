add_library(DnhMain OBJECT main.cpp)

target_include_directories(DnhMain PUBLIC include PRIVATE include/Main)

target_link_libraries(DnhMain PUBLIC DnhCore)
target_optimize_binary(DnhMain)