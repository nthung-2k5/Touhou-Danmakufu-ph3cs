# Embeds Graphics/shaders/*.glsl into a generated header (danmakufu::BuiltinShaders::<name>)
# that Graphics/Shader.cpp includes to compile the built-in shaders at startup. Re-runs
# whenever a .glsl file changes.
set(DNH_BUILTIN_SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Graphics/shaders")
file(GLOB DNH_BUILTIN_SHADER_SOURCES CONFIGURE_DEPENDS "${DNH_BUILTIN_SHADER_DIR}/*.glsl")

set(DNH_BUILTIN_SHADER_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/Graphics/shaders/Builtin.hpp")

add_custom_command(
    OUTPUT "${DNH_BUILTIN_SHADER_HEADER}"
    COMMAND ${CMAKE_COMMAND}
    -DDNH_SHADER_DIR=${DNH_BUILTIN_SHADER_DIR}
    -DDNH_OUTPUT_HEADER=${DNH_BUILTIN_SHADER_HEADER}
    -P "${CMAKE_SOURCE_DIR}/cmake/EmbedBuiltinShaders.cmake"
    DEPENDS ${DNH_BUILTIN_SHADER_SOURCES} "${CMAKE_SOURCE_DIR}/cmake/EmbedBuiltinShaders.cmake"
    COMMENT "Embedding built-in GLSL shaders into Builtin.hpp"
)

# The engine: everything of the executor but its application loop, as a library the executable and the tests link.
add_library(DnhEngine STATIC
    Engine.cpp
    Engine.hpp
    MainWindow.cpp

    File/FileManager.cpp

    ${DNH_BUILTIN_SHADER_HEADER}

    Input/MouseSteering.cpp
    Input/MouseSteering.hpp
    Input/ReplayInputManager.cpp

    Scripting/IScriptBackend.hpp
    Scripting/Luau/LuauBackend.cpp
    Scripting/Luau/LuauBackend.hpp
    Scripting/Luau/LuauBindings.g.cpp
    Scripting/Luau/LuauBindings.hpp
    Scripting/Luau/LuauReplayLib.cpp
    Scripting/Luau/LuauStage.cpp
    Scripting/Luau/LuauStage.hpp
    Scripting/Luau/LuauBindingSupport.hpp
    Scripting/ScriptHost.cpp
    Scripting/ScriptHost.hpp
    Scripting/ScriptWorld.cpp
    Scripting/ScriptWorld.hpp
    Scripting/Interop/AudioInterop.cpp
    Scripting/Interop/AudioInterop.hpp
    Scripting/Interop/DxScriptInterop.cpp
    Scripting/Interop/DxScriptInterop.hpp
    Scripting/Interop/Interop.hpp
    Scripting/Interop/StgInterop.cpp
    Scripting/Interop/StgInterop.hpp

    Scene/Label.cpp
    Scene/Label.hpp
    Scene/Menu.cpp
    Scene/Menu.hpp
    Scene/Scene.hpp
    Scene/SceneManager.cpp
    Scene/ScriptErrorOverlay.cpp
    Scene/ScriptErrorOverlay.hpp
    Scene/ScriptCatalog.cpp
    Scene/ScriptCatalog.hpp
    Scene/ScriptListing.cpp
    Scene/PackageLaunchScene.cpp
    Scene/PackageLaunchScene.hpp
    Scene/PlayerSelectScene.cpp
    Scene/PlayerSelectScene.hpp
    Scene/ReplayTestScene.cpp
    Scene/ReplayTestScene.hpp
    Scene/ScriptSelectScene.cpp
    Scene/ScriptSelectScene.hpp
    Scene/StageScene.cpp
    Scene/StageScene.hpp
    Scene/TitleScene.cpp
    Scene/TitleScene.hpp
    Utility/InputBindings.hpp

    Objects/DrawSequence.cpp
    Objects/DrawSequence.hpp
    Objects/DxObject.cpp
    Objects/DxObject.hpp
    Objects/DxUtility.cpp
    Objects/DxUtility.hpp
    Objects/DxUtilityIntersection.cpp
    Objects/Shapes.hpp

    Stg/StgCollisionDebug.cpp
    Stg/StgCollisionDebug.hpp
    Stg/StgCommon.cpp
    Stg/StgCommon.hpp
    Stg/StgEnemy.cpp
    Stg/StgEnemy.hpp
    Stg/StgEvents.hpp
    Stg/StgHarness.cpp
    Stg/StgHarness.hpp
    Stg/StgIntersection.cpp
    Stg/StgIntersection.hpp
    Stg/StgItem.cpp
    Stg/StgItem.hpp
    Stg/StgItemKind.hpp
    Stg/StgObjectBase.hpp
    Stg/StgObjectManager.cpp
    Stg/StgObjectManager.hpp
    Stg/StgPlayer.cpp
    Stg/StgPlayer.hpp
    Stg/StgProgram.cpp
    Stg/StgProgram.hpp
    Stg/StgAnimation.cpp
    Stg/StgFire.cpp
    Stg/StgSheet.cpp
    Stg/StgSheet.hpp
    Stg/StgShot.cpp
    Stg/StgShot.hpp
    Stg/StgStageController.cpp
    Stg/StgStageController.hpp

    MainWindow.hpp

    File/FileManager.hpp
)

add_subdirectory(Assets)
add_subdirectory(Audio)
add_subdirectory(Graphics)
add_subdirectory(Utility)

target_include_directories(DnhEngine
  # the engine's headers include each other from its root ("Graphics/Graphics.hpp"), and so do the executable and the tests
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    # Graphics/Shader.cpp does #include "shaders/Builtin.hpp" (relative to itself, i.e. as
    # if from Graphics/) but the generated header lives under generated/Graphics/shaders/,
    # not generated/shaders/ - this second path lets that quote-include reach it. Pre-existing
    # gap: the plain "generated" dir above never covered this on its own.
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Graphics"
)

target_link_libraries(DnhEngine PUBLIC
    # MainWindow and Graphics use the inline members of the application class (Main/Application.hpp), but its entry point
    # (main.cpp) belongs in the executable only
    $<COMPILE_ONLY:DnhMain>
    DnhInput
    DnhConfiguration
    DnhArchive::Reader
    DnhWindowing
    DnhScriptCore
    DnhScriptLuau
    DnhBulletProgram
    unofficial::luau::Luau.VM

    lfreist-hwinfo::hwinfo
    glm::glm-header-only
    ${DNH_SDL3_IMAGE_TARGET}
    ${DNH_SDL3_MIXER_TARGET}
    SDL3_ttf::SDL3_ttf
    Taskflow::Taskflow
    ctre::ctre
    assimp::assimp
  PRIVATE
    tomlplusplus::tomlplusplus # the shot and item sheets (Stg/StgSheet.cpp)
)

# The executable: the entry point (DnhMain), the application loop and the Windows resources, over the engine.
add_executable(DnhExecutor Application.cpp)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME ${DNH_EXECUTOR_NAME}
)

# The icon and version information, from DnhExecutor.rc.in with the project's version
if(WIN32)
  set(DNH_EXECUTOR_ICON "${CMAKE_CURRENT_SOURCE_DIR}/th_dnh_sx.ico")
  configure_file(DnhExecutor.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/DnhExecutor.rc" @ONLY)
  target_sources(DnhExecutor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/DnhExecutor.rc")
endif()

target_link_libraries(DnhExecutor PRIVATE DnhMain DnhEngine)
target_optimize_binary(DnhEngine)
dnh_precompiled_headers(DnhEngine OWN)
target_optimize_binary(DnhExecutor)
dnh_precompiled_headers(DnhExecutor)
dnh_utf8_code_page(DnhExecutor)

# The rest of the game folder, copied next to the executable on every build so an edited file is what the next run loads:
#  - local assets that are not in the repository (the ph3sx files the bundled scripts use: script/default_system, the ExRumia
#    and default player pictures), from DNH_GAME_ASSETS_DIR when that folder exists (configure again after creating it)
#  - game/: the system pictures and scripts the engine itself loads (resource/), the license and the readme
#  - the Luau side: the standard library (script/stdlib) and the bundled scripts (ExRumia, the default player) from luau/script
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
    "${CMAKE_SOURCE_DIR}/game" "$<TARGET_FILE_DIR:DnhExecutor>"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${CMAKE_SOURCE_DIR}/luau/script" "$<TARGET_FILE_DIR:DnhExecutor>/script"
  # what an editor with luau-lsp needs for completion and type checking: the definitions (types/) and the settings that point at them
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${CMAKE_SOURCE_DIR}/luau/types" "$<TARGET_FILE_DIR:DnhExecutor>/types"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${CMAKE_SOURCE_DIR}/luau/.vscode" "$<TARGET_FILE_DIR:DnhExecutor>/.vscode"
  # starter scripts to copy under script/ (see template/README.md)
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
    "${CMAKE_SOURCE_DIR}/luau/template" "$<TARGET_FILE_DIR:DnhExecutor>/template"
  COMMENT "Copying the game files, the Luau scripts and their editor definitions"
  VERBATIM)
add_dependencies(DnhExecutor game_files)

# The .NET scripting backend (option DNH_ENABLE_DOTNET): Coral hosts the runtime, managed/Danmakufu.Host is the scripts' API.
if(DNH_ENABLE_DOTNET)
  add_subdirectory("${CMAKE_SOURCE_DIR}/external/Coral" "${CMAKE_BINARY_DIR}/external/Coral")

  target_sources(DnhEngine PRIVATE
      Scripting/DotNet/DotNetBackend.cpp
      Scripting/DotNet/DotNetBackend.hpp
      Scripting/DotNet/DotNetBindings.g.cpp
      Scripting/DotNet/DotNetBindings.hpp
  )
  target_compile_definitions(DnhEngine PRIVATE DNH_WITH_DOTNET=1)
  target_link_libraries(DnhEngine PRIVATE Coral.Native)

  # `dotnet build` of Coral.Managed, the script host and the sample scripts, one after the other: the script projects build
  # Danmakufu.Host into its own obj folder, which two builds running at once would fight over.
  set(DNH_DOTNET_CONFIG "$<IF:$<CONFIG:Debug>,Debug,Release>")
  set(DNH_MANAGED_DIR "$<TARGET_FILE_DIR:DnhExecutor>/managed")
  file(GLOB_RECURSE DNH_MANAGED_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/managed/*.cs" "${CMAKE_SOURCE_DIR}/managed/*.csproj"
       "${CMAKE_SOURCE_DIR}/managed/*.props" "${CMAKE_SOURCE_DIR}/managed/*.targets")
  list(FILTER DNH_MANAGED_SOURCES EXCLUDE REGEX "/(obj|bin)/")
  add_custom_target(dotnet_host
    COMMAND "${DOTNET_EXECUTABLE}" build "${CORAL_MANAGED_PROJECT}" -c ${DNH_DOTNET_CONFIG} -o "${DNH_MANAGED_DIR}" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/managed/Danmakufu.Host/Danmakufu.Host.csproj" -c ${DNH_DOTNET_CONFIG} -o "${DNH_MANAGED_DIR}" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/managed/Samples/HelloSprite/HelloSprite.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/hello_cs" --nologo -v q
    # the default player and the ExRumia sample stage (next to their pictures, which the Luau copy of those folders provides)
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/managed/Scripts/DefaultPlayer/DefaultPlayer.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/player/default_player" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/managed/Scripts/ExRumia/ExRumia.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/script/ExRumia" --nologo -v q
    # the project template: `dotnet new install <engine>/template/csharp`, then `dotnet new danmakufu-script` (docs/scripting/csharp/getting-started.md)
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${CMAKE_SOURCE_DIR}/managed/Templates/danmakufu-script" "$<TARGET_FILE_DIR:DnhExecutor>/template/csharp"
    # the packages script projects build with (Danmakufu.Sdk, and the Danmakufu.Host API it references), as a local NuGet feed:
    # a project made with `--engine` lists this folder in its nuget.config
    COMMAND "${DOTNET_EXECUTABLE}" pack "${CMAKE_SOURCE_DIR}/managed/Danmakufu.Host/Danmakufu.Host.csproj" -c ${DNH_DOTNET_CONFIG}
            -o "$<TARGET_FILE_DIR:DnhExecutor>/packages" --nologo -v q
    COMMAND "${DOTNET_EXECUTABLE}" pack "${CMAKE_SOURCE_DIR}/managed/Danmakufu.Sdk/Danmakufu.Sdk.csproj" -c ${DNH_DOTNET_CONFIG}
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
