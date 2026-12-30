# Fills the game folder beside DnhExecutor. Included by src/executor.cmake, in the scope that makes the target.

# The rest of the game folder, copied next to the executable on every build so an edited file is what the next run loads:
#  - local assets that are not in the repository (the ph3sx files the bundled scripts use: script/default_system, the ExRumia
#    and default player pictures), from DNH_GAME_ASSETS_DIR when that folder exists (configure again after creating it)
#  - data/game/, laid out as it is shipped: the system pictures the engine itself loads (resource/), the Luau standard library
#    (script/stdlib) and the bundled scripts (ExRumia, the default player, the samples), what an editor with luau-lsp needs for
#    completion and type checking (types/, .vscode/), starter scripts to copy under script/ (template/), the third-party notices and the readme
# in that order, so the repository's files win over stale local copies.
set(DNH_GAME_ASSETS_DIR "${CMAKE_SOURCE_DIR}/game-assets" CACHE PATH
    "Local game files that are not in the repository, copied into the game folder on every build when the folder exists")
set(DNH_COPY_GAME_ASSETS)
if(IS_DIRECTORY "${DNH_GAME_ASSETS_DIR}")
  set(DNH_COPY_GAME_ASSETS COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${DNH_GAME_ASSETS_DIR}" "$<TARGET_FILE_DIR:DnhExecutor>")
else()
  message(STATUS "No local game assets at ${DNH_GAME_ASSETS_DIR}: the bundled scripts will miss the ph3sx pictures, and the "
    "replay and collision tests skip themselves")
endif()
add_custom_target(game_files
  ${DNH_COPY_GAME_ASSETS}
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${CMAKE_SOURCE_DIR}/data/game" "$<TARGET_FILE_DIR:DnhExecutor>"
  COMMENT "Copying the game files"
  VERBATIM)
add_dependencies(DnhExecutor game_files)

# The managed half of the .NET scripting backend: the host, the samples, the template and the packages
if(DNH_ENABLE_DOTNET)
  # `dotnet build` of Coral.Managed, the script host and the sample scripts, one after the other: the script projects build
  # Danmakufu.Host into its own obj folder, which two builds running at once would fight over.
  set(DNH_DOTNET_CONFIG "$<IF:$<CONFIG:Debug>,Debug,Release>")
  set(DNH_MANAGED_DIR "$<TARGET_FILE_DIR:DnhExecutor>/managed")
  file(GLOB_RECURSE DNH_MANAGED_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/extras/dotnet/*.cs" "${CMAKE_SOURCE_DIR}/extras/dotnet/*.csproj"
       "${CMAKE_SOURCE_DIR}/extras/dotnet/*.props" "${CMAKE_SOURCE_DIR}/extras/dotnet/*.targets")
  list(FILTER DNH_MANAGED_SOURCES EXCLUDE REGEX "/(obj|bin)/")
  add_custom_target(dotnet_host
    COMMAND "${DOTNET_EXECUTABLE}" build "${CORAL_MANAGED_PROJECT}" -c ${DNH_DOTNET_CONFIG} -o "${DNH_MANAGED_DIR}" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/extras/dotnet/src/Danmakufu.Host/Danmakufu.Host.csproj" -c ${DNH_DOTNET_CONFIG} -o "${DNH_MANAGED_DIR}" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/extras/dotnet/examples/HelloSprite/HelloSprite.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/hello_cs" --nologo -v q
    # the default player and the ExRumia sample stage (next to their pictures, which the Luau copy of those folders provides)
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/extras/dotnet/examples/DefaultPlayer/DefaultPlayer.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/player/default_player" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/extras/dotnet/examples/ExRumia/ExRumia.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/ExRumia" --nologo -v q
    # the project template: `dotnet new install <engine>/template/csharp`, then `dotnet new danmakufu-script` (docs/scripting/csharp/getting-started.md)
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${CMAKE_SOURCE_DIR}/extras/dotnet/data/templates/danmakufu-script" "$<TARGET_FILE_DIR:DnhExecutor>/template/csharp"
    # the packages script projects build with (Danmakufu.Sdk, and the Danmakufu.Host API it references), as a local NuGet feed:
    # a project made with `--engine` lists this folder in its nuget.config
    COMMAND "${DOTNET_EXECUTABLE}" pack "${CMAKE_SOURCE_DIR}/extras/dotnet/src/Danmakufu.Host/Danmakufu.Host.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/packages" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" pack "${CMAKE_SOURCE_DIR}/extras/dotnet/src/Danmakufu.Sdk/Danmakufu.Sdk.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/packages" --nologo -v q
    SOURCES ${DNH_MANAGED_SOURCES}
    COMMENT "Building the managed host and the C# sample scripts"
    VERBATIM)
  add_dependencies(DnhExecutor dotnet_host)

  # nethost.lib is an import library: the executable needs nethost.dll beside it
  if(WIN32)
    add_custom_command(TARGET DnhExecutor POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${DOTNET_HOST_NATIVE_DIR}/nethost.dll" "$<TARGET_FILE_DIR:DnhExecutor>")
  endif()
endif()
