# One source tree for every library and program: src/danmakufu/, whose folders follow the namespaces. Each library has a file of its
# own here that lists its sources. An include of ours is written from src/: "danmakufu/core/Log.hpp".

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------
include(core.cmake)
include(bullet.cmake)
include(script_core.cmake)
include(luau.cmake)
include(windowing.cmake)
include(archive.cmake)
include(main.cmake)
include(input.cmake)
include(configuration.cmake)

# ---------------------------------------------------------------------------
# The engine
# ---------------------------------------------------------------------------
if(DNH_ENABLE_DOTNET)
  # here, so that its variables reach both the engine and the game folder (tools/cmake/GameFolder.cmake)
  add_subdirectory("${CMAKE_SOURCE_DIR}/external/Coral" "${CMAKE_BINARY_DIR}/external/Coral")
endif()
include(engine.cmake)

# ---------------------------------------------------------------------------
# Programs
# ---------------------------------------------------------------------------
include(executor.cmake)
include(config.cmake)
include(archiver.cmake)
