# The executable: the entry point (DnhMain), the application loop and the Windows resources, over the engine.
add_executable(DnhExecutor danmakufu/apps/executor/Application.cpp)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME ${DNH_EXECUTOR_NAME}
)

# The icon and version information, from DnhExecutor.rc.in with the project's version
if(WIN32)
  set(DNH_EXECUTOR_ICON "${CMAKE_CURRENT_SOURCE_DIR}/danmakufu/apps/executor/th_dnh_ph3cs.ico")
  configure_file(DnhExecutor.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/DnhExecutor.rc" @ONLY)
  target_sources(DnhExecutor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/DnhExecutor.rc")
endif()

target_link_libraries(DnhExecutor PRIVATE DnhMain DnhEngine)
target_optimize_binary(DnhExecutor)
dnh_precompiled_headers(DnhExecutor)
dnh_utf8_code_page(DnhExecutor)

# What is copied and built beside the executable: the game folder, and the managed half of the .NET backend
include(GameFolder)
