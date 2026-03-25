add_library(DnhWindow OBJECT Window.cpp ImGuiWindow.cpp)

target_include_directories(DnhWindow PUBLIC include PRIVATE include/Windowing)

find_package(glbinding CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

target_link_libraries(DnhWindow PUBLIC DnhCore glbinding::glbinding imgui::imgui)
target_optimize_binary(DnhWindow)

