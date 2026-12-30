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
    ${DNH_BUILTIN_SHADER_HEADER}

    # <files>
    Engine.cpp
    Engine.hpp
    MainWindow.cpp
    MainWindow.hpp

    Assets/Asset.hpp
    Assets/AssetLoader.hpp
    Assets/AssetManager.hpp
    Assets/AssetRegistry.cpp
    Assets/AssetRegistry.hpp
    Assets/PreloadList.hpp

    Audio/Audio.cpp
    Audio/Audio.hpp
    Audio/AudioIOStream.hpp
    Audio/AudioPlayer.cpp
    Audio/AudioPlayer.hpp
    Audio/AudioSource.cpp
    Audio/AudioSource.hpp

    DebugUi/AssetInfoPanel.hpp
    DebugUi/ImGuiLogWindow.cpp
    DebugUi/ImGuiLogWindow.hpp
    DebugUi/ScriptErrorOverlay.cpp
    DebugUi/ScriptErrorOverlay.hpp
    DebugUi/SystemPanel.cpp
    DebugUi/SystemPanel.hpp

    File/FileManager.cpp
    File/FileManager.hpp

    Geometry/Intersect.cpp
    Geometry/Intersect.hpp
    Geometry/Shapes.hpp

    Graphics/ArgbColor.hpp
    Graphics/Camera.cpp
    Graphics/Camera.hpp
    Graphics/FrameRenderer.cpp
    Graphics/FrameRenderer.hpp
    Graphics/GL.hpp
    Graphics/GLDebug.cpp
    Graphics/GLState.cpp
    Graphics/GLState.hpp
    Graphics/Graphics.cpp
    Graphics/Graphics.hpp
    Graphics/ImageDecode.cpp
    Graphics/ImageDecode.hpp
    Graphics/ImageEncode.cpp
    Graphics/ImageEncode.hpp
    Graphics/LayerOrder.cpp
    Graphics/LayerOrder.hpp
    Graphics/Mesh.cpp
    Graphics/Mesh.hpp
    Graphics/Pipeline.cpp
    Graphics/Pipeline.hpp
    Graphics/RenderLayer.cpp
    Graphics/RenderLayer.hpp
    Graphics/RenderObject.cpp
    Graphics/RenderObject.hpp
    Graphics/RenderState.cpp
    Graphics/RenderState.hpp
    Graphics/Shader.cpp
    Graphics/Shader.hpp
    Graphics/ShaderTranslator.cpp
    Graphics/ShaderTranslator.hpp
    Graphics/Texture.cpp
    Graphics/Texture.hpp
    Graphics/Types.hpp
    Graphics/UBO.hpp
    Graphics/Vertex.hpp
    Graphics/VertexBuffer.cpp
    Graphics/VertexBuffer.hpp

    Input/InputBindings.hpp
    Input/ReplayInputManager.cpp
    Input/ReplayInputManager.hpp

    Objects/ColorMath.cpp
    Objects/ColorMath.hpp
    Objects/DrawSequence.cpp
    Objects/DrawSequence.hpp
    Objects/MeshObject.cpp
    Objects/MeshObject.hpp
    Objects/ObjectManager.cpp
    Objects/ObjectManager.hpp
    Objects/PrimitiveObjects.cpp
    Objects/PrimitiveObjects.hpp
    Objects/ScriptObject.cpp
    Objects/ScriptObject.hpp
    Objects/TextObject.cpp
    Objects/TextObject.hpp

    Scene/Label.cpp
    Scene/Label.hpp
    Scene/Menu.cpp
    Scene/Menu.hpp
    Scene/PackageLaunchScene.cpp
    Scene/PackageLaunchScene.hpp
    Scene/PlayerSelectScene.cpp
    Scene/PlayerSelectScene.hpp
    Scene/ReplayTestScene.cpp
    Scene/ReplayTestScene.hpp
    Scene/Scene.hpp
    Scene/SceneManager.cpp
    Scene/ScriptCatalog.cpp
    Scene/ScriptCatalog.hpp
    Scene/ScriptListing.cpp
    Scene/ScriptSelectScene.cpp
    Scene/ScriptSelectScene.hpp
    Scene/StageScene.cpp
    Scene/StageScene.hpp
    Scene/TitleScene.cpp
    Scene/TitleScene.hpp

    Scripting/IScriptBackend.hpp
    Scripting/ScriptHost.cpp
    Scripting/ScriptHost.hpp
    Scripting/ScriptWorld.cpp
    Scripting/ScriptWorld.hpp

    Scripting/Interop/AudioInterop.cpp
    Scripting/Interop/AudioInterop.hpp
    Scripting/Interop/GraphicsInterop.cpp
    Scripting/Interop/GraphicsInterop.hpp
    Scripting/Interop/Interop.hpp
    Scripting/Interop/InteropSupport.hpp
    Scripting/Interop/ItemInterop.cpp
    Scripting/Interop/ItemInterop.hpp
    Scripting/Interop/MeshInterop.cpp
    Scripting/Interop/MeshInterop.hpp
    Scripting/Interop/MovementInterop.cpp
    Scripting/Interop/MovementInterop.hpp
    Scripting/Interop/ObjectInterop.cpp
    Scripting/Interop/ObjectInterop.hpp
    Scripting/Interop/PrimitiveInterop.cpp
    Scripting/Interop/PrimitiveInterop.hpp
    Scripting/Interop/ShotInterop.cpp
    Scripting/Interop/ShotInterop.hpp
    Scripting/Interop/StageInterop.cpp
    Scripting/Interop/StageInterop.hpp
    Scripting/Interop/StageSupport.hpp
    Scripting/Interop/SystemInterop.cpp
    Scripting/Interop/SystemInterop.hpp
    Scripting/Interop/TextInterop.cpp
    Scripting/Interop/TextInterop.hpp

    Scripting/Luau/LuauBackend.cpp
    Scripting/Luau/LuauBackend.hpp
    Scripting/Luau/LuauBindings.g.cpp
    Scripting/Luau/LuauBindings.hpp
    Scripting/Luau/LuauBindingSupport.hpp
    Scripting/Luau/LuauReplayLib.cpp
    Scripting/Luau/LuauStage.cpp
    Scripting/Luau/LuauStage.hpp

    Stage/Animation.cpp
    Stage/Animation.hpp
    Stage/CollisionDebug.cpp
    Stage/CollisionDebug.hpp
    Stage/Enemy.cpp
    Stage/Enemy.hpp
    Stage/Events.hpp
    Stage/Fire.cpp
    Stage/Fire.hpp
    Stage/Intersection.cpp
    Stage/Intersection.hpp
    Stage/ItemKind.hpp
    Stage/MouseSteering.cpp
    Stage/MouseSteering.hpp
    Stage/Movement.cpp
    Stage/Movement.hpp
    Stage/MovePatterns.cpp
    Stage/MovePatterns.hpp
    Stage/ObjectManager.cpp
    Stage/ObjectManager.hpp
    Stage/Player.cpp
    Stage/Player.hpp
    Stage/ProgramRunner.cpp
    Stage/ProgramRunner.hpp
    Stage/SheetReader.cpp
    Stage/SheetReader.hpp
    Stage/StageController.cpp
    Stage/StageController.hpp
    Stage/StageObject.hpp
    Stage/StageWorld.cpp
    Stage/StageWorld.hpp

    Stage/Item/ItemData.cpp
    Stage/Item/ItemData.hpp
    Stage/Item/ItemManager.cpp
    Stage/Item/ItemManager.hpp
    Stage/Item/ItemObject.cpp
    Stage/Item/ItemObject.hpp

    Stage/Shot/CurveLaser.cpp
    Stage/Shot/CurveLaser.hpp
    Stage/Shot/Laser.cpp
    Stage/Shot/Laser.hpp
    Stage/Shot/NormalShot.cpp
    Stage/Shot/NormalShot.hpp
    Stage/Shot/PatternGenerator.cpp
    Stage/Shot/PatternGenerator.hpp
    Stage/Shot/ShotData.cpp
    Stage/Shot/ShotData.hpp
    Stage/Shot/ShotManager.cpp
    Stage/Shot/ShotManager.hpp
    Stage/Shot/ShotObject.cpp
    Stage/Shot/ShotObject.hpp
    Stage/Shot/ShotTargets.hpp

    Text/GlyphAtlas.cpp
    Text/GlyphAtlas.hpp
    Text/MarkupParser.hpp
    Text/Text.cpp
    Text/Text.hpp
    Text/TextRenderer.cpp
    Text/TextRenderer.hpp

    Utility/Encoding.cpp
    Utility/Encoding.hpp
    Utility/ErrorUtility.cpp
    Utility/ErrorUtility.hpp
    Utility/FpsController.cpp
    Utility/FpsController.hpp
    Utility/RandProvider.cpp
    Utility/RandProvider.hpp
    Utility/ScriptPath.cpp
    Utility/ScriptPath.hpp
    Utility/StringUtils.cpp
    Utility/StringUtils.hpp
    Utility/System.cpp
    Utility/System.hpp
    Utility/SystemFont.hpp
    # </files>
)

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
    tomlplusplus::tomlplusplus # the shot and item sheets (Stage/SheetReader.cpp)
)

target_optimize_binary(DnhEngine)
dnh_precompiled_headers(DnhEngine OWN)

# The .NET scripting backend (option DNH_ENABLE_DOTNET): Coral hosts the runtime, managed/Danmakufu.Host is the scripts' API.
if(DNH_ENABLE_DOTNET)
  target_sources(DnhEngine PRIVATE
      Scripting/DotNet/DotNetBackend.cpp
      Scripting/DotNet/DotNetBackend.hpp
      Scripting/DotNet/DotNetBindings.g.cpp
      Scripting/DotNet/DotNetBindings.hpp
  )
  target_compile_definitions(DnhEngine PRIVATE DNH_WITH_DOTNET=1)
  target_link_libraries(DnhEngine PRIVATE Coral.Native)
endif()
