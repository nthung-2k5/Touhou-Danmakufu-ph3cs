include("${CMAKE_SOURCE_DIR}/cmake/DotNetHost.cmake")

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

    Common/DnhReplay.cpp

    File/FileManager.cpp

    ${DNH_BUILTIN_SHADER_HEADER}

    Input/ReplayInputManager.cpp

    Scripting/DotNetHost.cpp
    Scripting/DotNetHost.hpp

    Scene/Label.cpp
    Scene/Label.hpp
    Scene/Menu.cpp
    Scene/Menu.hpp
    Scene/Scene.hpp
    Scene/SceneManager.cpp
    Scene/ScriptCatalog.cpp
    Scene/ScriptCatalog.hpp
    Scene/PlayerSelectScene.cpp
    Scene/PlayerSelectScene.hpp
    Scene/ScriptSelectScene.cpp
    Scene/ScriptSelectScene.hpp
    Scene/StageScene.cpp
    Scene/StageScene.hpp
    Scene/TitleScene.cpp
    Scene/TitleScene.hpp
    Utility/InputBindings.hpp

    GcLib/DxObject.cpp
    GcLib/DxObject.hpp
    GcLib/DxScript.cpp
    GcLib/DxScript.hpp
    GcLib/DxScriptInterop.cpp
    GcLib/DxScriptInterop.hpp
    GcLib/DxScriptObjClone.cpp
    GcLib/DxUtility.cpp
    GcLib/DxUtility.hpp
    GcLib/DxUtilityIntersection.cpp
    GcLib/ScriptManager.cpp
    GcLib/ScriptManager.hpp
    GcLib/Shapes.hpp

    GcLib/gstd/ScriptClient.cpp
    GcLib/gstd/ScriptClient.hpp
    GcLib/gstd/Task.cpp
    GcLib/gstd/Task.hpp

    GcLib/gstd/Script/Parser.cpp
    GcLib/gstd/Script/Parser.hpp
    GcLib/gstd/Script/Script.cpp
    GcLib/gstd/Script/Script.hpp
    GcLib/gstd/Script/ScriptFunction.cpp
    GcLib/gstd/Script/ScriptFunction.hpp
    GcLib/gstd/Script/ScriptLexer.cpp
    GcLib/gstd/Script/ScriptLexer.hpp
    GcLib/gstd/Script/Value.cpp
    GcLib/gstd/Script/Value.hpp
    GcLib/gstd/Script/ValueVector.cpp
    GcLib/gstd/Script/ValueVector.hpp

    Common/DnhCommon.cpp
    Common/DnhCommon.hpp
    Common/DnhGcLibImpl.cpp
    Common/DnhGcLibImpl.hpp
    Common/DnhReplay.hpp
    Common/DnhScript.cpp
    Common/DnhScript.hpp
    Common/StgCommon.cpp
    Common/StgCommon.hpp
    Common/StgCommonData.cpp
    Common/StgCommonData.hpp
    Common/StgControlScript.cpp
    Common/StgControlScript.hpp
    Common/StgEnemy.cpp
    Common/StgEnemy.hpp
    Common/StgHarness.cpp
    Common/StgHarness.hpp
    Common/StgIntersection.cpp
    Common/StgIntersection.hpp
    Common/StgInterop.cpp
    Common/StgInterop.hpp
    Common/StgItem.cpp
    Common/StgItem.hpp
    Common/StgObjectBase.hpp
    Common/StgPackageController.cpp
    Common/StgPackageController.hpp
    Common/StgPackageScript.cpp
    Common/StgPackageScript.hpp
    Common/StgPlayer.cpp
    Common/StgPlayer.hpp
    Common/StgShot.cpp
    Common/StgShot.hpp
    Common/StgStageController.cpp
    Common/StgStageController.hpp
    Common/StgStageScript.cpp
    Common/StgStageScript.hpp
    Common/StgSystem.cpp
    Common/StgSystem.hpp
    Common/StgUserExtendScene.cpp
    Common/StgUserExtendScene.hpp

    resource.h
    Constant.hpp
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
    ${DOTNET_HOST_INCLUDE_DIR}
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
    ${DOTNET_HOST_LIBRARY}
)

if (WIN32)
    # hwinfo's static WMI wrapper needs these, and GNU ld resolves archives left-to-right, so they
    # must come after every hwinfo_*.a - CMAKE_CXX_STANDARD_LIBRARIES is appended last on the link line.
    set(CMAKE_CXX_STANDARD_LIBRARIES "${CMAKE_CXX_STANDARD_LIBRARIES} -lwbemuuid -loleaut32 -lole32")

    # nethost.lib is an import library - the executable needs nethost.dll beside it at run time.
    add_custom_command(TARGET DnhExecutor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DOTNET_HOST_NATIVE_DIR}/nethost.dll" "$<TARGET_FILE_DIR:DnhExecutor>"
        VERBATIM)
endif ()

# GcLib/DxScriptInterop.hpp's exports need to land in the dynamic symbol table for managed
# script code to resolve via NativeLibrary.GetMainProgramHandle() (see Sprite2D.cs) - on Windows
# __declspec(dllexport) alone is enough, but ELF executables need to be told to keep their
# exported symbols dynamic at link time.
if (NOT WIN32)
    target_link_options(DnhExecutor PRIVATE -rdynamic)
endif ()

# M3: the managed script-hosting runtime (see Scripting/DotNetHost.hpp, GcLib/DxScriptInterop.hpp).
# Danmakufu.Host.dll + its .runtimeconfig.json/.deps.json land next to DnhExecutor.exe, where
# DotNetHost::initialize() expects to find them at run time. HelloSprite is the M3 proof-of-concept
# script, loaded manually for now (see Application.cpp) - a real script-discovery/load-by-path API
# is future work (see plan's "explicitly deferred" list).
dnh_add_managed_project(DnhExecutor "${CMAKE_SOURCE_DIR}/managed/Danmakufu.Host/Danmakufu.Host.csproj")
dnh_add_managed_project(DnhExecutor "${CMAKE_SOURCE_DIR}/managed/Samples/HelloSprite/HelloSprite.csproj" "script/hello")
# The ported ph3sx sample scripts, listed by the script-select screen.
dnh_add_managed_project(DnhExecutor "${CMAKE_SOURCE_DIR}/managed/Scripts/Samples/Samples.csproj" "script/sample")
dnh_add_managed_project(DnhExecutor "${CMAKE_SOURCE_DIR}/managed/Scripts/ExRumia/ExRumia.csproj" "script/ExRumia")
dnh_add_managed_project(DnhExecutor "${CMAKE_SOURCE_DIR}/managed/Scripts/DefaultPlayer/DefaultPlayer.csproj" "script/player/default_player")

# Standalone correctness test for Assets/AssetManager.hpp - deliberately independent of the
# main DnhExecutor target (no SDL/GPU/GcLib), so it builds and runs even while DnhExecutor
# itself does not (see Assets/test/AssetManagerTest.cpp's header comment). Links DnhCore for
# Log::instance()/Path's out-of-line pieces and Taskflow for tf::Executor; DnhArchive::Reader
# and DnhConfiguration are pulled in only so File/FileManager.hpp's #includes resolve (the
# test never calls FileManager, so their .cpp files are never actually linked in/needed).
add_executable(AssetManagerTest Assets/test/AssetManagerTest.cpp)
target_include_directories(AssetManagerTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(AssetManagerTest PRIVATE DnhCore DnhArchive::Reader DnhConfiguration Taskflow::Taskflow)
target_compile_features(AssetManagerTest PRIVATE cxx_std_23)
