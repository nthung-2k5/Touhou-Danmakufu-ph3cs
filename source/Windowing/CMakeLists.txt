add_library(DnhWindow OBJECT Window.cpp ImGuiWindow.cpp)

target_include_directories(DnhWindow PUBLIC include PRIVATE include/Windowing)

target_link_libraries(DnhWindow PUBLIC DnhCore glad_gl_core_46 imgui::imgui ${DNH_SDL3_IMAGE_TARGET})
target_optimize_binary(DnhWindow)

