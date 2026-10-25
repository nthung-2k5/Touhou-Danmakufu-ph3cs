add_library(DnhWindow OBJECT Window.cpp ImGuiWindow.cpp)

target_include_directories(DnhWindow PUBLIC include PRIVATE include/Windowing)

find_package(imgui CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
if(TARGET SDL3_image::SDL3_image-static)
  set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image-static)
else()
  set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image) # shared-library triplets (e.g. x64-windows)
endif()

target_link_libraries(DnhWindow PUBLIC DnhCore glad_gl_core_46 imgui::imgui ${DNH_SDL3_IMAGE_TARGET})
target_optimize_binary(DnhWindow)

