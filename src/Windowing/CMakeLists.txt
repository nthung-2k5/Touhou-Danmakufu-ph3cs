add_library(DnhWindowing STATIC Window.cpp ImGuiWindow.cpp)

target_include_directories(DnhWindowing PUBLIC include PRIVATE include/Windowing)

target_link_libraries(DnhWindowing PUBLIC DnhCore glad_gl_core_46 imgui::imgui ${DNH_SDL3_IMAGE_TARGET})
target_optimize_binary(DnhWindowing)
dnh_precompiled_headers(DnhWindowing)

