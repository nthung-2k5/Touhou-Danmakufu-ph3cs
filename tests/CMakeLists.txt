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
    native/CommonDataTest.cpp
    native/ConfigurationTest.cpp
    native/DisplayScalingTest.cpp
    native/DrawOrderTest.cpp
    native/FileAccessTest.cpp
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
    native/StgAnimationTest.cpp
    native/StgFireTest.cpp
    native/StgProgramReplayTest.cpp
    native/StdlibMathTest.cpp
    native/StdlibStagesTest.cpp
    native/StdlibTweenTest.cpp
    native/StdlibTaskOwnerTest.cpp
    native/StdlibPathTest.cpp
    native/StdlibNativeTest.cpp
    native/TaskSchedulerTest.cpp
    native/TooltipTest.cpp
)

# A replay file the first (managed) host wrote, read back by the native ReplayFile.
target_compile_definitions(DnhTests PRIVATE DNH_TEST_REPLAYS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/replays")
# The bundled Luau library, for the tests of its pure-Luau modules.
target_compile_definitions(DnhTests PRIVATE DNH_TEST_STDLIB_DIR="${CMAKE_SOURCE_DIR}/luau/script/stdlib")
dnh_precompiled_headers(DnhTests OWN)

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

add_test(NAME DnhTests COMMAND DnhTests)

# The regression test of the whole stack: plays a synthetic replay of the ExRumia stage headless through the real
# executor (script host, STG harness, renderer) and compares a trace report with the committed one. It needs a GL
# context, so it carries the "gpu" label (CI skips it), and it skips itself when the scripts are not in place. The scripts are
# ExRumia and the default player in luau/script; the committed report (traceHash, score, ...) is what the first, C#, version of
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
      -P "${CMAKE_CURRENT_SOURCE_DIR}/replays/RunReplayTest.cmake"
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
      -P "${CMAKE_CURRENT_SOURCE_DIR}/replays/RunReplayTest.cmake"
  )
  set_tests_properties(replay_spell PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")

  # Collision through the real executor, which the unit tests of the shapes cannot reach: collision_shapes checks that the
  # engine hits with rectangles and capsules where it should (tests/collision/ShapeCheck.lua prints PASS or FAIL for each
  # behaviour), and collision_hits compares what touched what, in order, with a committed report (CollisionMix.lua: lasers,
  # erasing shots, bombs and every shape at once, which the ExRumia replay does not use).
  set(DNH_COLLISION_TESTS "${CMAKE_CURRENT_SOURCE_DIR}/collision")
  set(DNH_COLLISION_ARGUMENTS
    "-DEXE=$<TARGET_FILE:DnhExecutor>"
    "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
    "-DSOURCE=${DNH_COLLISION_TESTS}"
    "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
  )
  add_test(
    NAME collision_shapes
    COMMAND "${CMAKE_COMMAND}" ${DNH_COLLISION_ARGUMENTS}
      -DNAME=collision_shapes -DSTAGE=ShapeCheck.lua -DMAX_FRAMES=1500
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/collision_shapes.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  add_test(
    NAME collision_hits
    COMMAND "${CMAKE_COMMAND}" ${DNH_COLLISION_ARGUMENTS}
      -DNAME=collision_hits -DSTAGE=CollisionMix.lua -DMAX_FRAMES=1783
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/collision_hits.report.json"
      "-DEXPECTED=${DNH_COLLISION_TESTS}/collision_hits.expected.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Bullets fired from descriptions (Shot.fire, obj:emit) against the old create and addPattern calls they replace: the two
  # must make the very same shots, every frame (tests/fire/FireCheck.lua prints PASS or FAIL for each pattern).
  add_test(
    NAME fire_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fire"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=fire_check -DSTAGE=FireCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/fire_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Bullet programs on the stage (tests/program/ProgramCheck.lua): against motions, uniforms, groups, leave(), emitted children.
  add_test(
    NAME program_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/program"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=program_check -DSTAGE=ProgramCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/program_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Scenes (Scene.start / Scene.play): their results, the tasks they own, closing, when they first run; and boss steps declared as data
  # (tests/scene/SceneCheck.lua).
  add_test(
    NAME scene_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=scene_check -DSTAGE=SceneCheck.lua -DMAX_FRAMES=300
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/scene_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Sprite animation files (obj:animate, obj.anim) shown by the stage, and named draw layers (tests/scene/AnimationCheck.lua).
  add_test(
    NAME animation_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=animation_check -DSTAGE=AnimationCheck.lua -DMAX_FRAMES=120
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/animation_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # What covers what within a draw layer (drawOrder, bringToFront ...), read back from rendered pixels (tests/scene/DrawOrderCheck.lua).
  add_test(
    NAME draw_order_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=draw_order_check -DSTAGE=DrawOrderCheck.lua -DMAX_FRAMES=240
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/draw_order_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # A sprite whose rectangles were never set shows its whole texture (tests/scene/SpriteRectsCheck.lua).
  add_test(
    NAME sprite_rects_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=sprite_rects_check -DSTAGE=SpriteRectsCheck.lua -DMAX_FRAMES=240
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/sprite_rects_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Texts share one open font per face and size and keep their own size and style (tests/scene/TextFontsCheck.lua).
  add_test(
    NAME text_fonts_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=text_fonts_check -DSTAGE=TextFontsCheck.lua -DMAX_FRAMES=120
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/text_fonts_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  set_tests_properties(text_fonts_check PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")
  # Tweens of drawn objects and of stage objects' looks, in the engine (tests/scene/TweenCheck.lua).
  add_test(
    NAME tween_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=tween_check -DSTAGE=TweenCheck.lua -DMAX_FRAMES=400
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/tween_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Pictures and sounds loaded in the background, missing and broken files included (tests/scene/PreloadCheck.lua).
  add_test(
    NAME preload_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=preload_check -DSTAGE=PreloadCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/preload_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # 3D models loaded in the background, with their pictures (tests/scene/MeshPreloadCheck.lua).
  add_test(
    NAME mesh_preload_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=mesh_preload_check -DSTAGE=MeshPreloadCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/mesh_preload_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # What a package keeps when a stage it started ends: preloaded sounds (tests/scene/StageEndCheck.lua).
  add_test(
    NAME stage_end_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=stage_end_check -DSTAGE=StageEndCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/stage_end_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # A spell card has a magic circle only when its step starts one (tests/scene/MagicCircleCheck.lua).
  add_test(
    NAME magic_circle_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=magic_circle_check -DSTAGE=MagicCircleCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/magic_circle_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Draw layers scripts define: hundreds next to one another, ranges, shots and items (tests/scene/LayerCheck.lua).
  add_test(
    NAME layer_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=layer_check -DSTAGE=LayerCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/layer_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Fully transparent pixels are not drawn in any blend mode (tests/scene/TransparentPixelsCheck.lua).
  add_test(
    NAME transparent_pixels_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=transparent_pixels_check -DSTAGE=TransparentPixelsCheck.lua -DMAX_FRAMES=900
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/transparent_pixels_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # A transition shows the last picture of the scene before it from its first frame on (tests/scene/TransitionCheck.lua).
  add_test(
    NAME transition_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=transition_check -DSTAGE=TransitionCheck.lua -DMAX_FRAMES=240
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/transition_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # The player's bomb called by a script (tests/scene/PlayerBombCheck.lua).
  add_test(
    NAME player_bomb_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=player_bomb_check -DSTAGE=PlayerBombCheck.lua -DMAX_FRAMES=100
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/player_bomb_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # A primitive's vertices through prim[i], the vertex arrays and the index list (tests/scene/PrimitiveVerticesCheck.lua).
  add_test(
    NAME primitive_vertices_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=primitive_vertices_check -DSTAGE=PrimitiveVerticesCheck.lua -DMAX_FRAMES=200
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/primitive_vertices_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Tasks and signal connections that belong to a drawn object end with it (tests/scene/ObjectOwnerCheck.lua).
  add_test(
    NAME object_owner_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=object_owner_check -DSTAGE=ObjectOwnerCheck.lua -DMAX_FRAMES=240
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/object_owner_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # What the listeners of the stage's events are given (tests/scene/StageEventCheck.lua).
  add_test(
    NAME stage_event_check
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scene"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      -DNAME=stage_event_check -DSTAGE=StageEventCheck.lua -DMAX_FRAMES=240
      "-DREPORT=${CMAKE_BINARY_DIR}/tests/stage_event_check.report.json"
      -P "${DNH_COLLISION_TESTS}/RunCollisionTest.cmake"
  )
  # Every sample stage (luau/script/sample) runs for a while without a script error (tests/samples/RunSampleSmoke.cmake).
  add_test(
    NAME sample_smoke
    COMMAND "${CMAKE_COMMAND}"
      "-DEXE=$<TARGET_FILE:DnhExecutor>"
      "-DWORKDIR=$<TARGET_FILE_DIR:DnhExecutor>"
      "-DREPLAY=${CMAKE_CURRENT_SOURCE_DIR}/replays/exrumia_synthetic.rpy"
      "-DREPORT_DIR=${CMAKE_BINARY_DIR}/tests/samples" -DMAX_FRAMES=600
      -P "${CMAKE_CURRENT_SOURCE_DIR}/samples/RunSampleSmoke.cmake"
  )
  set_tests_properties(collision_shapes collision_hits fire_check program_check scene_check animation_check draw_order_check sprite_rects_check object_owner_check tween_check primitive_vertices_check preload_check mesh_preload_check stage_end_check magic_circle_check layer_check transparent_pixels_check player_bomb_check transition_check stage_event_check sample_smoke PROPERTIES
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
        -P "${CMAKE_CURRENT_SOURCE_DIR}/replays/RunReplayTest.cmake"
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
        -P "${CMAKE_CURRENT_SOURCE_DIR}/replays/RunReplayTest.cmake"
    )
    set_tests_properties(replay_spell_dotnet PROPERTIES LABELS gpu TIMEOUT 600 SKIP_REGULAR_EXPRESSION "SKIP:")
  endif()
endif()

# The script bindings (the Luau table `native` and its editor definitions, luau/types/native.d.luau) are generated from the
# DNH_INTEROP_API declarations in the Interop headers. This fails when a generated file is stale or when an export has no declaration.
add_test(
  NAME interop_bindings
  COMMAND "${Python_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/gen_bindings.py" --check
)

# The editor support for Luau scripts (luau/types): definition files for the engine's globals and typed stubs of the standard library.
# LuauTypesCheck type-checks scripts against them the way luau-lsp does, so the declarations cannot drift from the real library:
# the sample scripts of the game folder must check cleanly (nonstrict, as a script written without annotations would).
add_executable(LuauTypesCheck "${CMAKE_SOURCE_DIR}/tools/luau_check/LuauCheck.cpp")
set_target_properties(LuauTypesCheck PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(LuauTypesCheck PRIVATE unofficial::luau::Luau.Analysis unofficial::luau::Luau.Ast unofficial::luau::Luau.Config)
set(DNH_LUAU_TYPES "${CMAKE_SOURCE_DIR}/luau/types")
set(DNH_LUAU_SCRIPTS "${CMAKE_SOURCE_DIR}/luau/script")
file(GLOB DNH_LUAU_CHECKED CONFIGURE_DEPENDS
    "${DNH_LUAU_TYPES}/examples/*.lua"
    "${DNH_LUAU_SCRIPTS}/ExRumia/*.lua"
    "${DNH_LUAU_SCRIPTS}/player/default_player/*.lua"
    "${DNH_LUAU_SCRIPTS}/sample/*.lua"
    "${DNH_LUAU_SCRIPTS}/hello/*.lua"
    "${CMAKE_SOURCE_DIR}/luau/template/*.lua"
)
add_test(
  NAME luau_types
  COMMAND LuauTypesCheck
    --defs "${DNH_LUAU_TYPES}/native.d.luau" --defs "${DNH_LUAU_TYPES}/engine.d.luau"
    --std "${DNH_LUAU_TYPES}/std" --game "${DNH_LUAU_SCRIPTS}"
    ${DNH_LUAU_CHECKED}
)
