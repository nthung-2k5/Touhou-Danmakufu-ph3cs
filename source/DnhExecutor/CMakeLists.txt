find_package(unofficial-luau CONFIG REQUIRED) # the Luau headers the generated bindings use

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

add_executable(DnhExecutor
    Application.cpp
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

    Objects/DxObject.cpp
    Objects/DxObject.hpp
    Objects/DxUtility.cpp
    Objects/DxUtility.hpp
    Objects/DxUtilityIntersection.cpp
    Objects/Shapes.hpp

    Objects/gstd/Task.cpp
    Objects/gstd/Task.hpp


    Common/StgCommon.cpp
    Common/StgCommon.hpp
    Common/StgEnemy.cpp
    Common/StgEnemy.hpp
    Common/StgEvents.hpp
    Common/StgHarness.cpp
    Common/StgHarness.hpp
    Common/StgIntersection.cpp
    Common/StgIntersection.hpp
    Common/StgItem.cpp
    Common/StgItem.hpp
    Common/StgObjectBase.hpp
    Common/StgObjectManager.cpp
    Common/StgObjectManager.hpp
    Common/StgPlayer.cpp
    Common/StgPlayer.hpp
    Common/StgShot.cpp
    Common/StgShot.hpp
    Common/StgStageController.cpp
    Common/StgStageController.hpp

    resource.h
    MainWindow.hpp

    File/FileManager.hpp
)

add_subdirectory(Assets)
add_subdirectory(Audio)
add_subdirectory(Graphics)
add_subdirectory(Utility)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME ${DNH_EXECUTOR_NAME}
)

# Resource file (version info, icon, manifest). It's a Visual Studio UTF-16 .rc that GNU windres
# can't read, so only MSVC builds embed it.
if(MSVC)
  target_sources(DnhExecutor PRIVATE DnhExecuter.rc)
endif()

target_include_directories(DnhExecutor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    Binding/include
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    # Graphics/Shader.cpp does #include "shaders/Builtin.hpp" (relative to itself, i.e. as
    # if from Graphics/) but the generated header lives under generated/Graphics/shaders/,
    # not generated/shaders/ - this second path lets that quote-include reach it. Pre-existing
    # gap: the plain "generated" dir above never covered this on its own.
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Graphics"
)

find_package(cpuid CONFIG REQUIRED)
#find_package(PhysFS REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
if(TARGET SDL3_image::SDL3_image-static)
  set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image-static)
else()
  set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image) # shared-library triplets (e.g. x64-windows)
endif()
find_package(SDL3_mixer CONFIG REQUIRED)
if(TARGET SDL3_mixer::SDL3_mixer-static)
  set(DNH_SDL3_MIXER_TARGET SDL3_mixer::SDL3_mixer-static)
else()
  set(DNH_SDL3_MIXER_TARGET SDL3_mixer::SDL3_mixer) # shared-library triplets (e.g. x64-windows)
endif()
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

target_include_directories(DnhExecutor PRIVATE ${PHYSFS_INCLUDE_DIR})

target_link_libraries(DnhExecutor PRIVATE
    DnhMain
    DnhInput
    DnhConfiguration
    DnhArchive::Reader
    DnhWindow
    DnhScriptCore
    DnhLuau
    unofficial::luau::Luau.VM

    cpuid::cpuid
    lfreist-hwinfo::hwinfo
    #    ${PHYSFS_LIBRARY}
    glm::glm-header-only
    ${DNH_SDL3_IMAGE_TARGET}
    ${DNH_SDL3_MIXER_TARGET}
    SDL3_ttf::SDL3_ttf
    Taskflow::Taskflow
    ctre::ctre
    assimp::assimp
)

# The Luau side of the game folder: the standard library (script/stdlib) and the bundled scripts (ExRumia, the default player),
# kept in luau/script and copied next to the executable on every build so an edited script is what the next run loads.
add_custom_target(luau_scripts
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
  COMMENT "Copying the Luau scripts and their editor definitions"
  VERBATIM)
add_dependencies(DnhExecutor luau_scripts)

    add_custom_command(TARGET DnhExecutor POST_BUILD
