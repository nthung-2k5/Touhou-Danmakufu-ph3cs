# Embeds graphics/shaders/*.glsl into a generated header (danmakufu::BuiltinShaders::<name>)
# that graphics/Shader.cpp includes to compile the built-in shaders at startup. Re-runs
# whenever a .glsl file changes.
set(DNH_BUILTIN_SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/danmakufu/graphics/shaders")
file(GLOB DNH_BUILTIN_SHADER_SOURCES CONFIGURE_DEPENDS "${DNH_BUILTIN_SHADER_DIR}/*.glsl")

set(DNH_BUILTIN_SHADER_HEADER "${CMAKE_BINARY_DIR}/generated/danmakufu/graphics/shaders/Builtin.hpp")

add_custom_command(
    OUTPUT "${DNH_BUILTIN_SHADER_HEADER}"
    COMMAND ${CMAKE_COMMAND}
    -DDNH_SHADER_DIR=${DNH_BUILTIN_SHADER_DIR}
    -DDNH_OUTPUT_HEADER=${DNH_BUILTIN_SHADER_HEADER}
    -P "${CMAKE_SOURCE_DIR}/tools/cmake/EmbedBuiltinShaders.cmake"
    DEPENDS ${DNH_BUILTIN_SHADER_SOURCES} "${CMAKE_SOURCE_DIR}/tools/cmake/EmbedBuiltinShaders.cmake"
    COMMENT "Embedding built-in GLSL shaders into Builtin.hpp"
)

# The engine: everything of the executor but its application loop, as a library the executable and the tests link.
add_library(DnhEngine STATIC
    ${DNH_BUILTIN_SHADER_HEADER}

    # <files>
    danmakufu/AssetRegistry.cpp
    danmakufu/AssetRegistry.hpp
    danmakufu/Engine.cpp
    danmakufu/Engine.hpp
    danmakufu/MainWindow.cpp
    danmakufu/MainWindow.hpp

    danmakufu/assets/Asset.hpp
    danmakufu/assets/AssetLoader.hpp
    danmakufu/assets/AssetManager.hpp
    danmakufu/assets/PreloadList.hpp

    danmakufu/audio/Audio.cpp
    danmakufu/audio/Audio.hpp
    danmakufu/audio/AudioIOStream.hpp
    danmakufu/audio/AudioPlayer.cpp
    danmakufu/audio/AudioPlayer.hpp
    danmakufu/audio/AudioSource.cpp
    danmakufu/audio/AudioSource.hpp

    danmakufu/debug_ui/AssetInfoPanel.hpp
    danmakufu/debug_ui/ImGuiLogWindow.cpp
    danmakufu/debug_ui/ImGuiLogWindow.hpp
    danmakufu/debug_ui/ScriptErrorOverlay.cpp
    danmakufu/debug_ui/ScriptErrorOverlay.hpp
    danmakufu/debug_ui/SystemPanel.cpp
    danmakufu/debug_ui/SystemPanel.hpp

    danmakufu/file/FileManager.cpp
    danmakufu/file/FileManager.hpp

    danmakufu/geometry/Intersect.cpp
    danmakufu/geometry/Intersect.hpp
    danmakufu/geometry/Shapes.hpp

    danmakufu/graphics/ArgbColor.hpp
    danmakufu/graphics/Camera.cpp
    danmakufu/graphics/Camera.hpp
    danmakufu/graphics/FrameRenderer.cpp
    danmakufu/graphics/FrameRenderer.hpp
    danmakufu/graphics/GL.hpp
    danmakufu/graphics/GLDebug.cpp
    danmakufu/graphics/GLState.cpp
    danmakufu/graphics/GLState.hpp
    danmakufu/graphics/Graphics.cpp
    danmakufu/graphics/Graphics.hpp
    danmakufu/graphics/ImageDecode.cpp
    danmakufu/graphics/ImageDecode.hpp
    danmakufu/graphics/ImageEncode.cpp
    danmakufu/graphics/ImageEncode.hpp
    danmakufu/graphics/LayerOrder.cpp
    danmakufu/graphics/LayerOrder.hpp
    danmakufu/graphics/Mesh.cpp
    danmakufu/graphics/Mesh.hpp
    danmakufu/graphics/Pipeline.cpp
    danmakufu/graphics/Pipeline.hpp
    danmakufu/graphics/RenderLayer.cpp
    danmakufu/graphics/RenderLayer.hpp
    danmakufu/graphics/RenderObject.cpp
    danmakufu/graphics/RenderObject.hpp
    danmakufu/graphics/RenderState.cpp
    danmakufu/graphics/RenderState.hpp
    danmakufu/graphics/Shader.cpp
    danmakufu/graphics/Shader.hpp
    danmakufu/graphics/ShaderTranslator.cpp
    danmakufu/graphics/ShaderTranslator.hpp
    danmakufu/graphics/Texture.cpp
    danmakufu/graphics/Texture.hpp
    danmakufu/graphics/Types.hpp
    danmakufu/graphics/UBO.hpp
    danmakufu/graphics/Vertex.hpp
    danmakufu/graphics/VertexBuffer.cpp
    danmakufu/graphics/VertexBuffer.hpp

    danmakufu/input/InputBindings.hpp
    danmakufu/input/ReplayInputManager.cpp
    danmakufu/input/ReplayInputManager.hpp

    danmakufu/interop/AudioInterop.cpp
    danmakufu/interop/AudioInterop.hpp
    danmakufu/interop/GraphicsInterop.cpp
    danmakufu/interop/GraphicsInterop.hpp
    danmakufu/interop/Interop.hpp
    danmakufu/interop/InteropSupport.hpp
    danmakufu/interop/ItemInterop.cpp
    danmakufu/interop/ItemInterop.hpp
    danmakufu/interop/MeshInterop.cpp
    danmakufu/interop/MeshInterop.hpp
    danmakufu/interop/MovementInterop.cpp
    danmakufu/interop/MovementInterop.hpp
    danmakufu/interop/ObjectInterop.cpp
    danmakufu/interop/ObjectInterop.hpp
    danmakufu/interop/PrimitiveInterop.cpp
    danmakufu/interop/PrimitiveInterop.hpp
    danmakufu/interop/ShotInterop.cpp
    danmakufu/interop/ShotInterop.hpp
    danmakufu/interop/StageInterop.cpp
    danmakufu/interop/StageInterop.hpp
    danmakufu/interop/StageRunInterop.cpp
    danmakufu/interop/StageRunInterop.hpp
    danmakufu/interop/StageSupport.hpp
    danmakufu/interop/SystemInterop.cpp
    danmakufu/interop/SystemInterop.hpp
    danmakufu/interop/TextInterop.cpp
    danmakufu/interop/TextInterop.hpp

    danmakufu/scene/Label.cpp
    danmakufu/scene/Label.hpp
    danmakufu/scene/Menu.cpp
    danmakufu/scene/Menu.hpp
    danmakufu/scene/MouseSteering.cpp
    danmakufu/scene/MouseSteering.hpp
    danmakufu/scene/PackageLaunchScene.cpp
    danmakufu/scene/PackageLaunchScene.hpp
    danmakufu/scene/PlayerSelectScene.cpp
    danmakufu/scene/PlayerSelectScene.hpp
    danmakufu/scene/ReplayTestScene.cpp
    danmakufu/scene/ReplayTestScene.hpp
    danmakufu/scene/Scene.hpp
    danmakufu/scene/SceneManager.cpp
    danmakufu/scene/ScriptCatalog.cpp
    danmakufu/scene/ScriptCatalog.hpp
    danmakufu/scene/ScriptListing.cpp
    danmakufu/scene/ScriptSelectScene.cpp
    danmakufu/scene/ScriptSelectScene.hpp
    danmakufu/scene/StageScene.cpp
    danmakufu/scene/StageScene.hpp
    danmakufu/scene/TitleScene.cpp
    danmakufu/scene/TitleScene.hpp

    danmakufu/script/ColorMath.cpp
    danmakufu/script/ColorMath.hpp
    danmakufu/script/DrawSequence.cpp
    danmakufu/script/DrawSequence.hpp
    danmakufu/script/MeshObject.cpp
    danmakufu/script/MeshObject.hpp
    danmakufu/script/ObjectManager.cpp
    danmakufu/script/ObjectManager.hpp
    danmakufu/script/PrimitiveObjects.cpp
    danmakufu/script/PrimitiveObjects.hpp
    danmakufu/script/ScriptObject.cpp
    danmakufu/script/ScriptObject.hpp
    danmakufu/script/TextObject.cpp
    danmakufu/script/TextObject.hpp

    danmakufu/scripting/EngineStageHost.cpp
    danmakufu/scripting/EngineStageHost.hpp
    danmakufu/scripting/IScriptBackend.hpp
    danmakufu/scripting/ScriptHost.cpp
    danmakufu/scripting/ScriptHost.hpp
    danmakufu/scripting/ScriptAssets.hpp
    danmakufu/scripting/ScriptWorld.cpp
    danmakufu/scripting/ScriptWorld.hpp

    danmakufu/scripting/luau/LuauBackend.cpp
    danmakufu/scripting/luau/LuauBackend.hpp
    danmakufu/scripting/luau/LuauBindings.g.cpp
    danmakufu/scripting/luau/LuauBindings.hpp
    danmakufu/scripting/luau/LuauBindingSupport.hpp
    danmakufu/scripting/luau/LuauReplayLib.cpp
    danmakufu/scripting/luau/LuauStage.cpp
    danmakufu/scripting/luau/LuauStage.hpp

    danmakufu/stage/Animation.cpp
    danmakufu/stage/Animation.hpp
    danmakufu/stage/CollisionDebug.cpp
    danmakufu/stage/CollisionDebug.hpp
    danmakufu/stage/Enemy.cpp
    danmakufu/stage/Enemy.hpp
    danmakufu/stage/Events.hpp
    danmakufu/stage/Fire.cpp
    danmakufu/stage/Fire.hpp
    danmakufu/stage/Intersection.cpp
    danmakufu/stage/Intersection.hpp
    danmakufu/stage/ItemKind.hpp
    danmakufu/stage/Movement.cpp
    danmakufu/stage/Movement.hpp
    danmakufu/stage/MovePatterns.cpp
    danmakufu/stage/MovePatterns.hpp
    danmakufu/stage/ObjectManager.cpp
    danmakufu/stage/ObjectManager.hpp
    danmakufu/stage/Player.cpp
    danmakufu/stage/Player.hpp
    danmakufu/stage/ProgramRunner.cpp
    danmakufu/stage/ProgramRunner.hpp
    danmakufu/stage/SheetReader.cpp
    danmakufu/stage/SheetReader.hpp
    danmakufu/stage/StageController.cpp
    danmakufu/stage/StageController.hpp
    danmakufu/stage/StageObject.hpp
    danmakufu/stage/StageWorld.cpp
    danmakufu/stage/StageWorld.hpp

    danmakufu/stage/item/ItemData.cpp
    danmakufu/stage/item/ItemData.hpp
    danmakufu/stage/item/ItemManager.cpp
    danmakufu/stage/item/ItemManager.hpp
    danmakufu/stage/item/ItemObject.cpp
    danmakufu/stage/item/ItemObject.hpp

    danmakufu/stage/shot/CurveLaser.cpp
    danmakufu/stage/shot/CurveLaser.hpp
    danmakufu/stage/shot/Laser.cpp
    danmakufu/stage/shot/Laser.hpp
    danmakufu/stage/shot/NormalShot.cpp
    danmakufu/stage/shot/NormalShot.hpp
    danmakufu/stage/shot/PatternGenerator.cpp
    danmakufu/stage/shot/PatternGenerator.hpp
    danmakufu/stage/shot/ShotData.cpp
    danmakufu/stage/shot/ShotData.hpp
    danmakufu/stage/shot/ShotManager.cpp
    danmakufu/stage/shot/ShotManager.hpp
    danmakufu/stage/shot/ShotObject.cpp
    danmakufu/stage/shot/ShotObject.hpp
    danmakufu/stage/shot/ShotTargets.hpp

    danmakufu/text/GlyphAtlas.cpp
    danmakufu/text/GlyphAtlas.hpp
    danmakufu/text/MarkupParser.hpp
    danmakufu/text/Text.cpp
    danmakufu/text/Text.hpp
    danmakufu/text/TextRenderer.cpp
    danmakufu/text/TextRenderer.hpp

    danmakufu/utility/Encoding.cpp
    danmakufu/utility/Encoding.hpp
    danmakufu/utility/ErrorUtility.cpp
    danmakufu/utility/ErrorUtility.hpp
    danmakufu/utility/FpsController.cpp
    danmakufu/utility/FpsController.hpp
    danmakufu/utility/RandProvider.cpp
    danmakufu/utility/RandProvider.hpp
    danmakufu/utility/ScriptPath.cpp
    danmakufu/utility/ScriptPath.hpp
    danmakufu/utility/StringUtils.cpp
    danmakufu/utility/StringUtils.hpp
    danmakufu/utility/System.cpp
    danmakufu/utility/System.hpp
    danmakufu/utility/SystemFont.hpp
    # </files>
)

target_link_libraries(DnhEngine PUBLIC
    # MainWindow and Graphics use the inline members of the application class (main/Application.hpp), but its entry point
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
    tomlplusplus::tomlplusplus # the shot and item sheets (stage/SheetReader.cpp)
)

target_optimize_binary(DnhEngine)
dnh_precompiled_headers(DnhEngine OWN)

# The .NET scripting backend (option DNH_ENABLE_DOTNET): Coral hosts the runtime, extras/dotnet/src/Danmakufu.Host is the scripts' API.
if(DNH_ENABLE_DOTNET)
  target_sources(DnhEngine PRIVATE
      danmakufu/scripting/dotnet/DotNetBackend.cpp
      danmakufu/scripting/dotnet/DotNetBackend.hpp
      danmakufu/scripting/dotnet/DotNetBindings.g.cpp
      danmakufu/scripting/dotnet/DotNetBindings.hpp
  )
  target_compile_definitions(DnhEngine PRIVATE DNH_WITH_DOTNET=1)
  target_link_libraries(DnhEngine PRIVATE Coral.Native)
endif()
