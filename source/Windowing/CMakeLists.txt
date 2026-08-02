add_library(DnhWindow OBJECT Window.cpp ImGuiWindow.cpp
)

target_include_directories(DnhWindow PUBLIC include PRIVATE include/Windowing)

find_package(imgui CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)

target_link_libraries(DnhWindow PUBLIC DnhCore imgui::imgui SDL3_image::SDL3_image-static)
target_optimize_binary(DnhWindow)

