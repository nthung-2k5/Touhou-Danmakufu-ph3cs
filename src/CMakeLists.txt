# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------
add_subdirectory(Core)
add_subdirectory(BulletProgram)
add_subdirectory(ScriptCore)
add_subdirectory(ScriptLuau)
add_subdirectory(Windowing)
add_subdirectory(Archive)
add_subdirectory(Main)
add_subdirectory(Input)
add_subdirectory(Configuration)

# ---------------------------------------------------------------------------
# The engine
# ---------------------------------------------------------------------------
if(DNH_ENABLE_DOTNET)
  # here, so that its variables reach both the engine and the game folder (cmake/GameFolder.cmake)
  add_subdirectory("${CMAKE_SOURCE_DIR}/external/Coral" "${CMAKE_BINARY_DIR}/external/Coral")
endif()
add_subdirectory(Engine)

# ---------------------------------------------------------------------------
# Programs
# ---------------------------------------------------------------------------
add_subdirectory(Apps/Executor)
add_subdirectory(Apps/Config)
add_subdirectory(Apps/Archiver)
