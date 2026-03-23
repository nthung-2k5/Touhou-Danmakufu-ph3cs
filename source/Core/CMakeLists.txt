add_library(DnhWindow OBJECT Window.cpp ImGuiWindow.cpp)

target_include_directories(DnhWindow PUBLIC include PRIVATE include/Core)

find_package(SDL3 CONFIG REQUIRED)
find_package(glbinding CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

target_link_libraries(DnhWindow PUBLIC SDL3::SDL3 DnhUtil glbinding::glbinding imgui::imgui)
target_precompile_headers(DnhWindow PUBLIC <SDL3/SDL.h>)
target_optimize_binary(DnhWindow)

