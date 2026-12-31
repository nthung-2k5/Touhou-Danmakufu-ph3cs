# Native unit tests. One executable (DnhTests, doctest) covering the libraries and header-only
# pieces that don't need a window or a GPU: Core, Archive, Configuration and the asset manager.
# Tests that need a GL context carry the "gpu" CTest label and are skipped in hosted CI
# (ctest -LE gpu).

# Header-only, so only the source is fetched: doctest 2.4.11's own CMakeLists.txt declares a minimum
# CMake version that CMake 4 no longer accepts.
CPMAddPackage(
    NAME doctest
    GITHUB_REPOSITORY doctest/doctest
    GIT_TAG v2.4.11
    DOWNLOAD_ONLY YES
)
add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE "${doctest_SOURCE_DIR}")
add_library(doctest::doctest ALIAS doctest)

add_executable(DnhTests
    native/main.cpp
    native/ArchiveTest.cpp
    native/AssetManagerTest.cpp
    native/BinaryIOTest.cpp
    native/BulletProgramTest.cpp
    native/CollisionTest.cpp
    native/ConfigurationTest.cpp
    native/DisplayScalingTest.cpp
    native/DrawOrderTest.cpp
    native/FileAccessTest.cpp
    native/FileManagerTest.cpp
    native/ImageDecodeTest.cpp
    native/LayerOrderTest.cpp
    native/LuauRuntimeTest.cpp
    native/MathTest.cpp
    native/MouseSteeringTest.cpp
    native/PathTest.cpp
    native/RecordBufferTest.cpp
    native/ReplayFileTest.cpp
    native/RoundedBoxTest.cpp
    native/ScriptCatalogTest.cpp
    native/ScriptHeaderTest.cpp
    native/ShaderTranslatorTest.cpp
    native/StageRunnerTest.cpp
    native/StageTraceTest.cpp
    native/StdlibCommonDataTest.cpp
    native/StdlibFlowTest.cpp
    native/AnimationTest.cpp
    native/FireTest.cpp
    native/ProgramReplayTest.cpp
    native/SheetTest.cpp
    native/StdlibMathTest.cpp
    native/StdlibStagesTest.cpp
    native/StdlibTweenTest.cpp
    native/StdlibTaskOwnerTest.cpp
    native/StdlibPathTest.cpp
    native/StdlibNativeTest.cpp
    native/TaskSchedulerTest.cpp
)

# A replay file the first (managed) host wrote, read back by the native ReplayFile.
target_compile_definitions(DnhTests PRIVATE DNH_TEST_REPLAYS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/replays")
# Shot and item sheets: samples the C# analyzer's tests read too, and those of the game folder.
target_compile_definitions(DnhTests PRIVATE DNH_TEST_SHEETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/sheets"
  DNH_TEST_GAME_DIR="${CMAKE_SOURCE_DIR}/data/game")
# The bundled Luau library, for the tests of its pure-Luau modules.
target_compile_definitions(DnhTests PRIVATE DNH_TEST_STDLIB_DIR="${CMAKE_SOURCE_DIR}/data/game/script/stdlib")
dnh_precompiled_headers(DnhTests OWN)
dnh_utf8_code_page(DnhTests)

target_include_directories(DnhTests PRIVATE native)

target_link_libraries(DnhTests PRIVATE
    doctest::doctest
    DnhEngine # only what the tests use is linked from it
    DnhCore
    DnhArchive::Reader
    DnhArchive::Writer
    DnhBulletProgram
    DnhConfiguration
    DnhScriptCore
    DnhScriptLuau
    unofficial::luau::Luau.VM
    Taskflow::Taskflow
)
target_compile_features(DnhTests PRIVATE cxx_std_23)

# Built into <build tree>/tests rather than the game folder (<build tree>/bin) so test runs never touch the game's working
# directory (config.dat, replays, ...).
set_target_properties(DnhTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")

# nethost.dll beside it, as beside the engine: without it Windows cannot start the program, and may show a message box that waits
# for a click instead of failing
if(WIN32 AND DNH_ENABLE_DOTNET)
  get_directory_property(DOTNET_HOST_NATIVE_DIR DIRECTORY "${CMAKE_SOURCE_DIR}/src" DEFINITION DOTNET_HOST_NATIVE_DIR)
  add_custom_command(TARGET DnhTests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${DOTNET_HOST_NATIVE_DIR}/nethost.dll" "$<TARGET_FILE_DIR:DnhTests>"
    VERBATIM)
endif()

add_test(NAME DnhTests COMMAND DnhTests)

# The regression test of the whole stack: plays a synthetic replay of the ExRumia stage headless through the real
# executor (script host, STG harness, renderer) and compares a trace report with the committed one. It needs a GL
# context, so it carries the "gpu" label (CI skips it), and it skips itself when the scripts are not in place. The scripts are
# ExRumia and the default player in data/game/script; the committed report (traceHash, score, ...) is what the first, C#, version of
# them produced, so it also pins the Luau port to the original behaviour.
if(TARGET DnhExecutor)
  add_test(
    NAME replay_regression
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSCRIPT=script/ExRumia/ExRumiaStage.lua"
      "-DTYPE="
      "-DPLAYER=script/player/default_player/RumiaPlayer.lua"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.expected.json"
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/exrumia_synthetic.luau.report.json"
      -DMAX_FRAMES=1800
      -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunReplayTest.cmake"
  )
  set_tests_properties(replay_regression PROPERTIES
    LABELS gpu
    TIMEOUT 600
    SKIP_REGULAR_EXPRESSION "SKIP:"
  )

  # The same replay with a player who cannot be hit, so the run lasts all 2400 frames of keys: past where the first test's
  # player is shot down (frame 1277) and into the spell card, whose big balls and their emitters it alone reaches.
  set(DNH_SPELL_REPLAY_ARGUMENTS
    "-DEXE=$<TARGET_FILE:DnhExecutor>"
    "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
    "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
    "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_spell.expected.json"
    -DINVINCIBLE=ON
    -DMAX_FRAMES=2400
  )
  add_test(
    NAME replay_spell
    COMMAND "${CMAKE_COMMAND}" ${DNH_SPELL_REPLAY_ARGUMENTS}
      "-DSCRIPT=script/ExRumia/ExRumiaStage.lua"
      "-DTYPE="
      "-DPLAYER=script/player/default_player/RumiaPlayer.lua"
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/exrumia_spell.luau.report.json"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunReplayTest.cmake"
  )
  set_tests_properties(replay_spell PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")

  # The checks below run a small stage of their own through the real executor (RunStageTest.cmake copies FOLDER into the game's
  # script folder for the run). Such a stage checks itself: it prints PASS or FAIL for each behaviour, then a summary, and closes.
  # FRAMES only ends one that hangs. With EXPECTED the run is compared with a committed report instead.
  function(dnh_add_stage_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "FOLDER;STAGE;FRAMES;EXPECTED" "")
    set(expected "")
    if(arg_EXPECTED)
      set(expected "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/stages/${arg_FOLDER}/${arg_EXPECTED}")
    endif()
    add_test(
      NAME ${name}
      COMMAND "${CMAKE_COMMAND}"
        "-DEXE=$<TARGET_FILE:DnhExecutor>"
        "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/stages/${arg_FOLDER}"
        "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
        -DNAME=${name} -DSTAGE=${arg_STAGE} -DMAX_FRAMES=${arg_FRAMES}
        "-DREPORT=${CMAKE_BINARY_DIR}/tests/${name}.report.json"
        ${expected}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunStageTest.cmake"
    )
    set_tests_properties(${name} PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")
  endfunction()

  # Collision, which the unit tests of the shapes cannot reach: that the engine hits with rectangles and capsules where it should, and
  # what touched what, in order (lasers, erasing shots, bombs and every shape at once, which the ExRumia replay does not use)
  dnh_add_stage_test(collision_shapes FOLDER collision STAGE ShapeCheck.lua FRAMES 1500)
  dnh_add_stage_test(collision_hits FOLDER collision STAGE CollisionMix.lua FRAMES 1783 EXPECTED collision_hits.expected.json)
  # Bullets fired from descriptions (Shot.fire, obj:emit) against the old create and addPattern calls: the very same shots, every frame
  dnh_add_stage_test(fire_check FOLDER fire STAGE FireCheck.lua FRAMES 900)
  # Bullet programs: against motions, uniforms, groups, leave(), emitted children
  dnh_add_stage_test(program_check FOLDER program STAGE ProgramCheck.lua FRAMES 900)
  # Scenes: their results, the tasks they own, closing, when they first run; and boss steps declared as data
  dnh_add_stage_test(scene_check FOLDER scene STAGE SceneCheck.lua FRAMES 300)
  # Sprite animation files (obj:animate, obj.anim) shown by the stage
  dnh_add_stage_test(animation_check FOLDER scene STAGE AnimationCheck.lua FRAMES 120)
  # What covers what within a draw layer (drawOrder, bringToFront ...), read back from rendered pixels
  dnh_add_stage_test(draw_order_check FOLDER scene STAGE DrawOrderCheck.lua FRAMES 240)
  # A sprite whose rectangles were never set shows its whole texture
  dnh_add_stage_test(sprite_rects_check FOLDER scene STAGE SpriteRectsCheck.lua FRAMES 240)
  # Texts share one open font per face and size and keep their own size and style
  dnh_add_stage_test(text_fonts_check FOLDER scene STAGE TextFontsCheck.lua FRAMES 120)
  # Tweens of drawn objects and of stage objects' looks
  dnh_add_stage_test(tween_check FOLDER scene STAGE TweenCheck.lua FRAMES 400)
  # Pictures, sounds and 3D models loaded in the background, missing and broken files included
  dnh_add_stage_test(preload_check FOLDER scene STAGE PreloadCheck.lua FRAMES 900)
  dnh_add_stage_test(mesh_preload_check FOLDER scene STAGE MeshPreloadCheck.lua FRAMES 900)
  # What a package keeps when a stage it started ends: preloaded sounds
  dnh_add_stage_test(stage_end_check FOLDER scene STAGE StageEndCheck.lua FRAMES 900)
  # Draw layers scripts define: hundreds next to one another, ranges, shots and items, and definitions that are refused
  dnh_add_stage_test(layer_check FOLDER scene STAGE LayerCheck.lua FRAMES 900)
  # Fully transparent pixels are not drawn in any blend mode
  dnh_add_stage_test(transparent_pixels_check FOLDER scene STAGE TransparentPixelsCheck.lua FRAMES 900)
  # A transition shows the last picture of the scene before it from its first frame on
  dnh_add_stage_test(transition_check FOLDER scene STAGE TransitionCheck.lua FRAMES 240)
  # A primitive's vertices through prim[i], the vertex arrays and the index list
  dnh_add_stage_test(primitive_vertices_check FOLDER scene STAGE PrimitiveVerticesCheck.lua FRAMES 200)
  # Tasks and signal connections that belong to a drawn object end with it
  dnh_add_stage_test(object_owner_check FOLDER scene STAGE ObjectOwnerCheck.lua FRAMES 240)
  # What the listeners of the stage's events are given, and the player's bomb called by a script
  dnh_add_stage_test(stage_event_check FOLDER scene STAGE StageEventCheck.lua FRAMES 600)
  # The built-in items: how they move, look, are picked up and scored, and the bonus items of cleared shots
  dnh_add_stage_test(item_check FOLDER scene STAGE ItemCheck.lua FRAMES 3000)

  # Every sample stage (data/game/script/sample) runs for a while without a script error (tests/runners/RunSampleSmoke.cmake).
  add_test(
    NAME sample_smoke
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      "-DREPORT_DIR=${CMAKE_BINARY_DIR}/tests/samples" -DMAX_FRAMES=600
      -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunSampleSmoke.cmake"
  )
  set_tests_properties(sample_smoke PROPERTIES
    LABELS gpu
    TIMEOUT 600
    SKIP_REGULAR_EXPRESSION "SKIP:"
  )

  # The same stage in C#, on the .NET backend (option DNH_ENABLE_DOTNET): it must reproduce the very same report.
  if(DNH_ENABLE_DOTNET)
    add_test(
      NAME replay_regression_dotnet
      COMMAND "${CMAKE_COMMAND}"
        "-DEXE=$<TARGET_FILE:DnhExecutor>"
        "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
        "-DSCRIPT=script/ExRumia/ExRumia.dll"
        "-DTYPE=ExRumia.ExRumiaStage"
        "-DPLAYER=script/player/default_player/DefaultPlayer.dll"
        "-DPLAYER_TYPE=DefaultPlayer.RumiaPlayer"
        "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.expected.json"
        "-DREPORT=${CMAKE_BINARY_DIR}/tests/exrumia_synthetic.dotnet.report.json"
        -DMAX_FRAMES=1800
        -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunReplayTest.cmake"
    )
    set_tests_properties(replay_regression_dotnet PROPERTIES
      LABELS gpu
      TIMEOUT 600
      SKIP_REGULAR_EXPRESSION "SKIP:"
    )
    add_test(
      NAME replay_spell_dotnet
      COMMAND "${CMAKE_COMMAND}" ${DNH_SPELL_REPLAY_ARGUMENTS}
        "-DSCRIPT=script/ExRumia/ExRumia.dll"
        "-DTYPE=ExRumia.ExRumiaStage"
        "-DPLAYER=script/player/default_player/DefaultPlayer.dll"
        "-DPLAYER_TYPE=DefaultPlayer.RumiaPlayer"
        "-DREPORT=${CMAKE_BINARY_DIR}/tests/exrumia_spell.dotnet.report.json"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/runners/RunReplayTest.cmake"
    )
    set_tests_properties(replay_spell_dotnet PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")
  endif()
endif()

# The script bindings (the Luau table `native` and its editor definitions, data/game/types/native.d.luau) are generated from the
# DNH_INTEROP_API declarations in the Interop headers. This fails when a generated file is stale, when an export has no declaration, or when the bundled
# Luau library calls a native that does not exist.
add_test(
  NAME interop_bindings
  COMMAND "${Python_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/gen_bindings.py" --check
)

# The engine's folders include each other in one direction only (the rules are in the script)
add_test(
  NAME include_directions
  COMMAND "${Python_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/check_includes.py"
)

# The converter of ph3's shot and item sheets (tools/convert_sheet.py)
add_test(
  NAME convert_sheet
  COMMAND "${Python_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/convert_sheet_test.py"
)

# The script that changes older scripts to the API's names of 2026-12-30 (tools/migrate_api.py)
add_test(
  NAME migrate_api
  COMMAND "${Python_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/migrate_api_test.py"
)

# The editor support for Luau scripts (data/game/types): definition files for the engine's globals and typed stubs of the standard library.
# LuauTypesCheck type-checks scripts against them the way luau-lsp does, so the declarations cannot drift from the real library:
# the sample scripts of the game folder must check cleanly (nonstrict, as a script written without annotations would).
add_executable(LuauTypesCheck "${CMAKE_SOURCE_DIR}/tools/luau_check/LuauCheck.cpp")
set_target_properties(LuauTypesCheck PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(LuauTypesCheck PRIVATE unofficial::luau::Luau.Analysis unofficial::luau::Luau.Ast unofficial::luau::Luau.Config)
set(DNH_LUAU_TYPES "${CMAKE_SOURCE_DIR}/data/game/types")
set(DNH_LUAU_SCRIPTS "${CMAKE_SOURCE_DIR}/data/game/script")
file(GLOB DNH_LUAU_CHECKED CONFIGURE_DEPENDS
    "${DNH_LUAU_TYPES}/examples/*.lua"
    "${DNH_LUAU_SCRIPTS}/ExRumia/*.lua"
    "${DNH_LUAU_SCRIPTS}/player/default_player/*.lua"
    "${DNH_LUAU_SCRIPTS}/sample/*.lua"
    "${DNH_LUAU_SCRIPTS}/hello/*.lua"
    "${CMAKE_SOURCE_DIR}/data/game/template/*.lua"
)
add_test(
  NAME luau_types
  COMMAND LuauTypesCheck
    --defs "${DNH_LUAU_TYPES}/native.d.luau" --defs "${DNH_LUAU_TYPES}/engine.d.luau"
    --std "${DNH_LUAU_TYPES}/std" --game "${DNH_LUAU_SCRIPTS}"
    ${DNH_LUAU_CHECKED}
)
