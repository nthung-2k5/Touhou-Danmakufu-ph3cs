# Restructuring plan

**Status:** all stages were carried out on 2026-12-30. The first commit is `ce237d52`; the tag `before-restructuring` is the state before it.

Written 2026-12-30 against `6aa4cdc6` on `develop`. Line numbers are of that commit.

**Goal:** a source tree whose folders, file names and type names say what is in them, with no change to what the engine does.

**Added while it was carried out:** `source/` is renamed to `src/`, in the same commit as stage 2. Up to stage 2 the plan names old paths under `source/`.

**Rule for every step:** no frame changes. The replay and collision reports under `tests/` are never updated by this work. If one differs, the step is wrong.

## Contents

| Stage | What | Breaks scripts or games? |
| --- | --- | --- |
| [0](#stage-0-prepare) | Prepare: push, record a baseline | no |
| [1](#stage-1-one-game-folder) | `luau/` merged into `game/`, smaller moves | no |
| [2](#stage-2-move-the-engine) | `source/DnhExecutor` becomes `src/Engine` and `src/Apps` | no |
| [3](#stage-3-rename-types-and-files) | `Dx*` and `Stg*` names, D3D constants | no |
| [4](#stage-4-one-namespace) | everything in `danmakufu` | no |
| [5](#stage-5-split-the-large-files) | the large files | no |
| [6](#stage-6-remove-the-include-cycles) | include cycles | no |
| [7](#stage-7-the-script-api) | script API: C# namespace, folders, `@std` groups | **yes: every script** |
| [8](#stage-8-rename-the-executable) | executable name | yes: small edits in the five sibling games |
| [9](#stage-9-the-pitchfork-layout) | the Pitchfork Layout: one include root, `data/`, `extras/` | no |

Stages 7 and 8 are the only ones that break scripts. They come together, so the games are migrated once, after stage 9.

Stages run in order. Each is one or more commits, and each commit builds and passes the [checks](#checks).

## Changes from the first proposal

Reading the build files closely changed four recommendations:

1. **No `sdk/` folder.** `luau/` merges into `game/` instead. `luau/script/.luaurc` points at `../types/std` and `luau/.vscode` at `types/`, so those folders must stay siblings both in the repository and in the shipped folder. Merging makes the repository match the shipped layout and needs no path edits in them.
2. **`managed/` stays where it is.** Its projects, CI, the API reference generator and the analyzer tests find each other and the repository root by relative depth. Moving it gains only a nicer name.
3. **Both MQO converters are kept.** `tools/MqoToObj` converts whole folders and applies the scale, rotation and translation of an object, which `tools/mqo2obj.py` does not; `E:/ReMPP/tools/import_assets.py` runs the Python one.
4. **The program folder is `Apps/Executor`, not `Apps/Player`.** "Player" already means the player's ship everywhere else.

## Stage 0: prepare

1. Push `develop`. It is 79 commits ahead of the last fetched `origin/develop`; let CI go green on it first.
2. Finish or commit other work. No other branch should be open during stages 1 to 5, since each touches most engine files.
3. Record the baseline: run all [checks](#checks) and keep the list of passed, failed and **skipped** tests. A test that starts skipping later is a failure (the stage tests print `SKIP:` when a game file is missing).
4. Tag the commit `before-restructuring`.
5. Add `.git-blame-ignore-revs`. Put the hash of each stage 3 and 4 commit in it, and run `git config blame.ignoreRevsFile .git-blame-ignore-revs`.

## Stage 1: one game folder

### Commit 1.1: merge `luau/` into `game/`

| From | To |
| --- | --- |
| `luau/script/` (with `.luaurc`) | `game/script/` |
| `luau/types/` | `game/types/` |
| `luau/template/` | `game/template/` |
| `luau/.vscode/` | `game/.vscode/` |

No file exists in both trees, so nothing is overwritten. `game-assets/` stays a separate local folder, because its files are not in the repository. The C# template still ships from `managed/Templates`.

Edits in the same commit:

| File | Change |
| --- | --- |
| `source/DnhExecutor/CMakeLists.txt` | `game_files`: four copies from `luau/` go; the copy of `game/` stays, after `game-assets/` |
| `tests/CMakeLists.txt` | `DNH_TEST_STDLIB_DIR`, `DNH_LUAU_TYPES`, `DNH_LUAU_SCRIPTS`, the `luau/template` glob |
| `tools/gen_bindings.py` | `LUAU_TYPES_OUTPUT`, `DS_SOURCE`, `DS_TYPES_OUTPUT`, `STUBS`, and the paths in its generated text |
| `tools/luau_check/LuauCheck.cpp` | paths in comments and help |
| `managed/Samples/HelloSprite/HelloSprite.csproj`, `managed/Scripts/{DefaultPlayer,ExRumia}/*.csproj` | `..\..\..\luau\script\` becomes `..\..\..\game\script\` |
| `mkdocs.yml`, comments in `tests/`, `managed/Danmakufu.Host.Tests/LayersTests.cs`, `source/.../DxIntersect.hpp` | mentions of `luau/` |
| `docs/scripting/` | `README.md`, `contributing/{add-engine-function,luau-runtime,tools,write-docs}.md`, `guides/script-errors.md` |

Then run `gen_bindings.py`. It rewrites every page in `docs/scripting/luau/api`, because each names its source file; that diff is expected.

**Extra check:** the list of `git ls-files game luau`, with the leading folder removed, must be identical before and after. The build only copies and never deletes, so an old build tree hides a missing file.

### Commit 1.2: C# samples in one place

`managed/Scripts/{DefaultPlayer,ExRumia}` move to `managed/Samples/`. The depth is the same, so their relative paths still work. Edit `managed/Danmakufu.slnx`, `source/DnhExecutor/CMakeLists.txt` (two build commands) and `docs/scripting/reference/samples.md`.

### Commit 1.3: test folders

| From | To |
| --- | --- |
| `tests/{collision,fire,program,scene,stress}/` | `tests/stages/{collision,fire,program,scene,stress}/` |
| `tests/collision/RunCollisionTest.cmake` | `tests/runners/RunStageTest.cmake` (it runs every stage test, not only collision) |
| `tests/replays/RunReplayTest.cmake` | `tests/runners/RunReplayTest.cmake` |
| `tests/samples/RunSampleSmoke.cmake` | `tests/runners/RunSampleSmoke.cmake` |
| `tests/tools/convert_sheet_test.py` | stays |
| `tests/{native,replays,sheets}/` | stay |

- **`.gitignore` trap:** `*.obj` is ignored except `!tests/scene/*.obj`. Change that line to `!tests/stages/scene/*.obj` **before** moving, or `preload_model.obj` drops out of the repository.
- Edit `tests/CMakeLists.txt`, `tools/collision_bench.ps1`, `docs/scripting/contributing/tests.md`, `README.md`, and the comments that name these paths.
- CTest names stay the same, so results compare with the baseline.

### Commit 1.4: delete what nothing uses

- `game/resource/script/System_SingleStage.txt` and `System_PluralStage.txt`: scripts for the removed VM, named only in two comments.

## Stage 2: move the engine

Files move and includes and paths change. No type is renamed and no code is edited.

### Commit 2.1: programs into `src/Apps`

| From | To | CMake target |
| --- | --- | --- |
| `source/DnhExecutor/Application.cpp`, `DnhExecutor.rc.in`, `th_dnh_sx.ico` | `src/Apps/Executor/` | `DnhExecutor` (unchanged) |
| `source/DnhConfig/` | `src/Apps/Config/` | `DnhConfig` (unchanged) |
| `source/FileArchiver/` | `src/Apps/Archiver/` | `FileArchiver` (unchanged) |
| `source/Main/` | stays: shared by all three | `DnhMain` |

Split `source/DnhExecutor/CMakeLists.txt` at the same time:

- `src/Engine/CMakeLists.txt`: the shaders and `DnhEngine`, including its .NET sources.
- `src/Apps/Executor/CMakeLists.txt`: `DnhExecutor`, its icon and version resource.
- `cmake/GameFolder.cmake`: `game_files`, `dotnet_host` and the copy of `nethost.dll`. These need the `DnhExecutor` target, so include it after the programs.

### Commit 2.2: the engine into `src/Engine`

`source/DnhExecutor/*` moves to `src/Engine/*` with its subfolders, except these:

| From | To | Why |
| --- | --- | --- |
| `Input/MouseSteering.{cpp,hpp}` | `Stg/` | it steers the player |
| `Utility/InputBindings.hpp` | `Input/` | |
| `Utility/ImGuiLogWindow.*`, `Graphics/SystemPanel.*`, `Assets/AssetInfoPanel.hpp`, `Scene/ScriptErrorOverlay.*` | `DebugUi/` | the developer panels, now in four folders |
| `Utility/MarkupParser.hpp` | `Text/` | only text markup uses it |
| `Graphics/DxText.*` | `Text/` | see stage 5 |
| `Objects/{Shapes,DxIntersect}.hpp`, `Objects/DxUtilityIntersection.cpp` | `Geometry/` | |

Edits in the same commit:

- The 61 includes that start with `../` become engine-root includes (`"Graphics/Texture.hpp"`), so later moves touch fewer lines.
- `tools/gen_bindings.py`: `HEADERS`, `LUAU_OUTPUT`, `DOTNET_CPP_OUTPUT` and the generated text. Regenerate.
- `cmake/EmbedBuiltinShaders.cmake`, `cmake/PrecompiledHeaders.cmake` (paths in comments), the root `CMakeLists.txt`, `tests/CMakeLists.txt`.
- `docs/scripting/contributing/{add-engine-function,architecture,cmake,tools}.md`, `docs/scripting/csharp/getting-started.md`, `external/Coral/FORK_PATCHES.md`, `managed/Danmakufu.Host/Danmakufu.Host.csproj`, `managed/Danmakufu.Analyzers/Assets/AnimationFile.cs`.
- List every header in CMake. `Assets/PreloadList.hpp`, `Objects/{DxIntersect,LegacyD3D}.hpp`, `Stg/{StgAnimation,StgFire}.hpp` and `Input/ReplayInputManager.hpp` are missing from the lists today.

`docs/documentation-plan.json` names old paths 66 times. It records finished work, so leave it alone.

## Stage 3: rename types and files

Pure renames, one commit per table. Run them only over `src/` and `tests/native/`, never over `managed/`, `game/` or `*.g.cpp`: C# has its own public `StgObject`, `StgSpriteObject` and `StgEvent`, which are script API.

Match whole words, longest name first (`DxScriptSpriteListObject2D` before `DxScriptSpriteObject2D`).

### Commit 3.1: shapes, into `danmakufu::geometry`

| Now | New |
| --- | --- |
| `DxShapeBase`, `DxPoint`, `DxCircle`, `DxEllipse`, `DxLine`, `DxWidthLine`, `DxRegularPolygon`, `DxRoundedBox`, `DxLine3D`, `DxTriangle3D` | the same without `Dx` (`DxShapeBase` becomes `Shape`) |
| class `DxIntersect` | `geometry::Intersect` |
| `DxIntersect.hpp`, `DxUtilityIntersection.cpp` | `Geometry/Intersect.{hpp,cpp}` |

### Commit 3.2: script objects, into `danmakufu::script`

| Now | New |
| --- | --- |
| `DxScriptObjectBase` | `script::ObjectBase` |
| `DxScriptObjectManager` | `script::ObjectManager` |
| `DxScript<Kind>Object[2D/3D]` | `script::<Kind>Object[2D/3D]`, for Render, Shader, Primitive, Sprite, SpriteList, Trajectory, ParticleList, Mesh, Text |
| `DxMath` | `script::ColorMath`; its one other function, `ComputeAutoDeleteClip`, moves to the stage in 3.3 |
| `Objects/DxObject.*`, `Objects/DxUtility.*` | `Objects/ScriptObject.*`, `Objects/ColorMath.*` |

The `Object` ending has to stay: `danmakufu` already has `Sprite2D`, `Sprite3D`, `SpriteList2D`, `ParticleList2D`, `Mesh` and `Text`, and files with `using namespace danmakufu` would see both.

### Commit 3.3: the stage, into `danmakufu::stage`

The folder `Stg/` becomes `Stage/`, and the existing namespace `danmakufu::stg` becomes `danmakufu::stage`. Type names lose `Stg` (`StgShotObject` becomes `stage::ShotObject`), except:

| Now | New | Why |
| --- | --- | --- |
| `StgHarness` | `stage::StageWorld` | "harness" suggests a test |
| `StgStageController` | `stage::StageController` | |
| `StgStageInformation` | `stage::StageInfo` | |
| `StgMovePattern_Line_Speed` and the like | `stage::LineSpeedPattern` and the like | |
| `StgIntersectionTarget_Circle` and the like | `stage::CircleTarget` and the like | |
| `StgItemObject_ScoreText` | `stage::ScoreTextItem` | |
| `stg::ProgramRunner`, `ProgramCatalog` | same names | `Program` alone is taken by the shader program |

| File now | File new |
| --- | --- |
| `StgCommon.*` | `Stage/Movement.*` |
| `StgStageController.*` | `Stage/StageController.*` |
| `StgHarness.*` | `Stage/StageWorld.*` |
| `StgObjectBase.hpp`, `StgObjectManager.*` | `Stage/ObjectBase.hpp`, `Stage/ObjectManager.*` |
| `StgProgram.*` | `Stage/ProgramRunner.*` |
| `StgSheet.*` | `Stage/SheetReader.*` |
| `StgX.*` for Animation, CollisionDebug, Enemy, Events, Fire, Intersection, Item, ItemKind, Player, Shot | `Stage/X.*` |

Tests: `tests/native/Stg{Animation,Fire,ProgramReplay,Sheet}Test.cpp` lose `Stg`. Edit the test list in `tests/CMakeLists.txt`.

Include paths need care: `Objects/ObjectManager`-style names now repeat across folders, so always include with the folder.

### Commit 3.4: D3D constants

`Objects/LegacyD3D.hpp` goes. The engine already has equivalents in `Graphics/RenderState.hpp`:

| Now | New | Values |
| --- | --- | --- |
| `D3DTEXTUREFILTERTYPE` | `TextureFilter` | the same numbers, 0 to 3 |
| `D3DCULL` | `CullMode` | D3D is 1 to 3, the engine 0 to 2 |
| `D3DPRIMITIVETYPE` | `PrimitiveType` | differ |
| `D3DCOLOR`, `D3DCOLOR_ARGB`, `D3DCOLOR_XRGB` | `ArgbColor` (`uint32_t`) and `argb()`, `rgb()` | the same layout |

This one is an edit, not a pure rename:

- `toD3DCull` and `toD3DPrimitiveType` in the interop, and the matching switches in `DxObject.cpp` (lines 68 to 83, 257 to 292 and 479 on), collapse into one conversion in the interop.
- The interop only ever makes the four primitive types the engine has, so the point list and triangle fan cases have no caller to keep.
- Check every place that stores or compares the raw number, not only those that name the type.

## Stage 4: one namespace

Move everything global into `danmakufu`. One commit per library, in dependency order: `Core`, `Input`, `Configuration`, then the engine headers still outside (`System`, `RandProvider`, `MarkupParser`, `CollisionDebug`), then `Apps`.

- **Stay outside:** macros, the `namespace std` additions in `Containers.hpp`, `Math.hpp`, `Std.hpp` and `Unicode.hpp`, and every `DNH_INTEROP_API` function.
- **Forward declarations are the trap.** `struct DnhConfiguration;` at global scope in `Engine.hpp` would quietly declare a second, different type. Search for every `^(class|struct) \w+;` in headers and move each with its type. There are 96 at the start of a line today, some already inside a namespace.
- `BulletProgram` does not use `Core` and needs no change.
- Last commit: remove `using namespace danmakufu;` from the six headers that have it: `Utility.hpp` and the former `StgCommon`, `StgEnemy`, `StgItem`, `StgPlayer` and `StgShot`. It is fine in `.cpp` files.

## Stage 5: split the large files

Code moves between files without edits. Names below are those after stage 3. One commit per source file.

### `Stage/Shot.*` (2,738 and 1,050 lines)

| New file in `Stage/Shot/` | Holds | `StgShot.cpp` lines |
| --- | --- | --- |
| `ShotManager` | manager | 19 to 227 |
| `ShotData` | data list, frame, data, vertex buffer container | 234 to 404 |
| `ShotObject` | base shot, delay parameter, `_DefaultShotRender` | 420 to 1089, 1258 on |
| `NormalShot` | normal shot | 1103 to 1376, without `_DefaultShotRender` |
| `Laser` | laser base, loose, straight | 1406 to 1935 |
| `CurveLaser` | curve laser, node ring | 1949 to 2315 |
| `PatternGenerator` | pattern shots | 2350 on |

`targetInSlot` (line 1093) is in an unnamed namespace; normal shots and three kinds of laser use it, so it goes in a private header, `ShotTargets.hpp`.

### Interop (2,324 and 1,551 lines)

Split headers and sources alike, by the prefix of the exported function:

| New file in `Scripting/Interop/` | Functions |
| --- | --- |
| `ObjectInterop` | `Dnh_Object_*`, `Dnh_Layer*`, render priorities, `ScriptObjectRegistry` |
| `PrimitiveInterop` | `Dnh_Primitive*`, `Dnh_Sprite*`, `Dnh_ParticleList*`, `Dnh_Trajectory3D_*` |
| `MeshInterop`, `TextInterop` | `Dnh_Mesh_*`; `Dnh_Text_*`, `Dnh_Font*` |
| `GraphicsInterop` | `Dnh_Graphics_*`, `Camera*`, `Fog`, `Shader`, `Material`, `Texture`, `Image`, render targets, `World`, `Window` |
| `SystemInterop` | `Dnh_Input_*`, `Dnh_System_*`, `Dnh_Script_*`, `Dnh_SetSceneResult`, `Stg_Replay_*`, frame rate and timing |
| `StageInterop` | `Stg_Info_*`, `Stg_Player_*`, `Stg_Enemy_*`, `Stg_Spell_*`, `Stg_Rand*`, events, pause, everything not listed |
| `ShotInterop` | `Stg_Shot_*`, the lasers, shot creation, shot data and queries, `Stg_Fire`, `Stg_Emitter_*`, `Stg_PatternShot_*`, `Stg_Program*` |
| `ItemInterop`, `MovementInterop` | `Stg_Item_*` and item creation; `Stg_Move_*`, `Stg_Object_*`, `Stg_Animation_*` |
| `InteropSupport.hpp` | the handle lookups now in the unnamed namespaces |

- `gen_bindings.py` reads every header in the folder, so it finds the new ones. The order of functions in the generated files follows file names and will change; regenerate all three outputs together.
- The set of exported names must be identical before and after. Compare the sorted names from the generated files.

### Others

| File | Split into |
| --- | --- |
| `Stage/Movement.*` | `Movement` (the move object) and `MovePatterns` |
| `Stage/Item.*` | `ItemManager`, `ItemData`, `ItemObject` |
| `Objects/ScriptObject.*` | `ScriptObject` (base, render, shader), `PrimitiveObjects`, `MeshObject`, `TextObject`, `ObjectManager` (with its render list) |
| `Utility/Utility.*` | `Encoding`, `StringUtils`, `ErrorUtility`, `ScriptPath` (`PathProperty`), `SystemFont` |
| `Text/DxText.*` | `GlyphAtlas`, `TextRenderer`, `Text` |

Other files over 600 lines stay whole, because each does one job: `RenderObject`, `StgProgram.cpp`, `LuauStage.cpp`, `Intersect.cpp`, `Core/Math.hpp`, the configuration tool's `MainWindow.cpp`, and the bullet program compiler and parser.

## Stage 6: remove the include cycles

These are real code changes, so each is its own commit.

| Cycle | Fix |
| --- | --- |
| `Utility` to `Assets` | `Utility.hpp` includes `AssetManager.hpp` and names it only in a comment. Remove the include and add what other files relied on it for. |
| `Assets` to `Graphics` and `Audio` | Move `AssetRegistry.*` to the engine root beside `Engine.*`. `Assets/` is then generic. **Ownership does not change:** `Graphics` still owns the registry, because its assets must be freed while the GL context is alive. |
| `Stage` to `DebugUi` | `ProgramCatalog` reports errors through a callback that `ScriptWorld` sets, instead of `engine().errorOverlay()` (three calls). |
| `Stage` to `Scripting`, programs | Define `programCatalog()` in `ScriptWorld.cpp`, or better, give the runner a reference to its catalog. |
| `Stage` to `Scripting`, player | `PlayerObject::_Decide` calls a function the script host sets on the stage controller. The `ScopedOwner` around the call moves with it and must still cover the whole call, or objects made in a listener lose their owner. |

Keep it that way with a small test, `tools/check_includes.py`, that fails when a folder includes one it may not:

| Folder | Must not include |
| --- | --- |
| `Utility`, `Geometry` | any other engine folder |
| `Assets` | `Graphics`, `Audio`, `Objects`, `Stage`, `Scripting`, `Scene` |
| `Graphics`, `Audio`, `Text` | `Objects`, `Stage`, `Scripting`, `Scene` |
| `Objects` | `Stage`, `Scripting`, `Scene` |
| `Stage` | `Scripting`, `Scene`, `DebugUi` |

The first run will show edges this plan did not look at. Fix them or list them as known exceptions in the script.

## Stage 7: the script API

C# scripts write `using Danmakufu;`, and both languages sort the library into the same groups. No type, function or member changes its name or what it does.

### The API version stays 1.0.0

Decided 2026-12-30: the engine is not stable yet, so breaking changes do not raise the version. What follows from that:

- `ApiVersion` cannot tell an old DLL from a new one. The script catalog has to (commit 7.2, "Old DLLs").
- NuGet keeps its cached 1.0.0 packages. Every game needs the cache cleared once; stage 8 says how.

### Commit 7.1: C# files into folders

Moves only. The namespace stays as it is in this commit. Everything is under `managed/Danmakufu.Host/`.

| Folder | Files (`.cs`) |
| --- | --- |
| `Core/` | `DanmakuTask`, `ITaskOwner`, `Result`, `Scene`, `Scheduler`, `Signal`, `TaskHandle`, `TaskManager`, `TaskOwner`, `Types`, `Yield` |
| `Game/` | `BossScene`, `Collider`, `DanmakufuScript`, `Enemy`, `Item`, `Player`, `PlayerAttempt`, `PlayerParts`, `PlayerScript`, `ScriptAttribute`, `SpellArea`, `Stage`, `StageEvents`, `StageFramework`, `StageRun`, `StageState`, `StgObject`, `StgObject.Collision`, `StgObject.Movement`, `StgSpriteObject` |
| `Bullets/` | `BulletProgram`, `Bullets`, `DS`, `PatternShot`, `Shot`, `Shot.Control`, `Shot.Lasers` |
| `Draw/` | `Animation`, `Camera`, `DanmakufuObject`, `DefaultEffects`, `Depth`, `Ease`, `IceMountainBackground`, `Layers`, `Material`, `Mesh`, `ParticleList`, `Placement`, `Primitive`, `RenderTexture`, `Shader`, `Sprite2D`, `Sprite3D`, `SpriteList2D`, `SpriteRects`, `Text`, `Texture`, `TexturedObject`, `Trajectory3D`, `Tween`, `Tween.Objects`, `VertexArray` |
| `Ui/` | `DefaultHud`, `EndScene`, `Hud`, `PauseScreen`, `ReplayScenes`, `SystemUi`, `Transition` |
| `Engine/` | `Actions`, `AssetLoad`, `CommonData`, `GameSystem`, `Input`, `Replay`, `Sound` |
| `Math/` | `MathDeg`, `RandomExtensions` |
| `Host/` | `ApiVersion`, `GlobalUsings`, `HostEntry`, `Native.g`, `NativeSupport`, `PauseMenu`, `ScriptCatalog`, `ScriptLoadContext`, `ScriptLog`, `SlowMotion`, `StageHandles`, `StageTrace` |

- `tools/gen_bindings.py`: `DOTNET_CS_OUTPUT` and the text that names `Native.g.cs`. `tests/replays/make_synthetic_replay.py` names `Replay.cs` in a comment.
- **Folders do not become namespaces.** One `using` has to be enough for a script. If an analyzer suggests matching them (IDE0130), switch it off in the project.

### Commit 7.2: the namespace

| What | Namespace now | New |
| --- | --- | --- |
| everything outside `Host/` | `Danmakufu.Host` | `Danmakufu` |
| `Host/` | `Danmakufu.Host` | unchanged |

The engine's own half keeps the name that describes it. `Danmakufu.Host` is inside `Danmakufu`, so it sees the API without a `using`. The other direction needs `global using Danmakufu.Host;` in `GlobalUsings.cs`.

The project, assembly and package also stay `Danmakufu.Host`. The SDK adds that reference by itself, so script authors never write the name.

**Names in strings are the trap:** the compiler does not check them.

| File | Change |
| --- | --- |
| `Scripting/DotNet/DotNetBackend.cpp` | `SCRIPT_BASE` becomes `Danmakufu.DanmakufuScript`, and `Danmakufu.Host.EndScene` becomes `Danmakufu.EndScene`. `ENTRY_TYPE`, `HOST_ASSEMBLY` and the load context stay. |
| `Host/ScriptCatalog.cs` | `AttributeNamespace`. If this is missed, every C# script silently vanishes from the script list. |
| `Host/ApiVersion.cs` | nothing: `HostName` is the assembly |
| `Danmakufu.Analyzers/Tasks/TaskAnalyzer.cs` | `HostNamespace` |
| `Danmakufu.Analyzers/Data/CommonDataGenerator.cs` | two attribute names, the generated `namespace`, three `global::` names |
| `Danmakufu.Analyzers/Assets/AssetsGenerator.cs` | `global::Danmakufu.Host.Scheduler` |
| `Danmakufu.Analyzers.CodeFixes/{MakeDanmakuTaskFix,WaitFramesFix}.cs` | `global::` names |
| `Danmakufu.ApiReference/ApiReferenceGenerator.cs` | `typeof(Danmakufu.Host.Shot)` |
| analyzer tests | `Harness.cs` and the expected text in `CommonDataGeneratorTests.cs` |
| `tools/gen_bindings.py`, `OwnershipTests.cs` | nothing: `Native` stays in `Danmakufu.Host` |

`DotNetBackend.cpp` and the managed host must change in one commit.

Also in this commit: the samples, the project template, the hand-written pages in `docs/scripting`, and the regenerated `docs/scripting/csharp/api` (175 pages).

**Old DLLs:** the catalog finds scripts by the attribute's full name, so a DLL built before the change would drop out of the list without a word. Let the catalog recognise the old name too, only to log that the script has to be built again. Add a test for it in `ScriptCatalogTests`.

### Commit 7.3: Luau modules into groups

The same groups as in C#, under `game/script/stdlib/` and `game/types/std/`. `@std/shot` becomes `@std/bullets/shot`.

| Group | Modules |
| --- | --- |
| `core/` | `class`, `color`, `enums`, `flow`, `rect`, `scene`, `signal`, `types` |
| `game/` | `bossscene`, `collider`, `enemy`, `events`, `item`, `player`, `playerparts`, `spellarea`, `stage`, `stages`, `stgobject`, `stgsprite` |
| `bullets/` | `ds`, `motion`, `patternshot`, `program`, `shape`, `shot`, `style` |
| `draw/` | `camera`, `ease`, `effects`, `icemountain`, `layers`, `material`, `objects`, `rendertexture`, `shader`, `texture`, `tween` |
| `ui/` | `hud`, `pause`, `replayscenes`, `textmenu`, `transition` |
| `engine/` | `actions`, `assetload`, `commondata`, `input`, `path`, `replayfiles`, `script`, `sound`, `system` |
| `math/` | `deg`, `geometry`, `mathx`, `matrix`, `rng` |
| `internal/` | `bulletspec`, `endscene`, `framework`, `framework_state`, `pausecontroller` |

`require` and the type checker both accept names with folders already, so neither needs a change. These do:

| Where | Change |
| --- | --- |
| `Scripting/Luau/LuauStage.hpp` | `FRAMEWORK_SCRIPT`, `PAUSE_CONTROLLER_SCRIPT` |
| `Scripting/Luau/LuauBackend.cpp` | the path of `endscene.lua` |
| `tools/gen_bindings.py` | `DS_SOURCE`, `DS_TYPES_OUTPUT`; the two `STUBS.glob` become `rglob`; module titles and the index show the group; `internal/` is left out of the reference |
| every `require("@std/...")` | about 1,100 mentions in 264 files under `game/`, `tests/` and `docs/scripting` |

- **Trap:** `gen_bindings.py` looks for misspelt natives under `DS_SOURCE.parent`. Once `ds.lua` is in `bullets/`, that covers one group instead of the library, and the check still passes. Give it the library's root.
- Reference pages stay flat (`luau/api/shot.md`). Module names are unique, so no link breaks.
- `require` accepts `internal/` like any other group. The name is a warning, not a lock.
- No forwarding files for the old names. An old `require` fails with "module not found".

### Commit 7.4: migration script

- `tools/migrate_api.py <folder>`: replaces `Danmakufu.Host` with `Danmakufu` in `.cs` files and `@std/<module>` with its new name in `.lua` and `.luau` files. It skips `bin/` and `obj/`, and lists its changes without writing unless given `--write`.
- It must leave the four `Danmakufu.Host` types that stay (`HostEntry`, `ScriptLoadContext`, `ScriptCatalog`, `ScriptEntry`) alone and report them. One game needs a hand edit: `ReBoSM/Package.cs` line 614 calls `ScriptLoadContext.PathOf`, so that file also needs `using Danmakufu.Host;`.
- Add a page to `docs/scripting/` on updating older scripts, with the module table above.

### After stage 8: the games

Copy each folder first, since none is under git. Then run the script on it, build, and play one stage.

| Game | `.cs` files that name `Danmakufu.Host` | Projects |
| --- | --- | --- |
| ReMPP | 80 | 1 |
| ReRSS | 142 | 2 |
| ReBoSM | 121 | 1 |
| ReHSoB | 39 | 1 |
| ReSoHW | 3 | 1 |

None of them has Luau scripts.

## Stage 8: rename the executable

`th_dnh_ph3sx` is the parent project's name. This plan uses `th_dnh_ph3cs`. `th_dnh.def`, `config.dat` and the `data/` folder keep their names, so games and saves are unaffected.

In this repository: `DNH_EXECUTOR_NAME` in `CMakeLists.txt`, `DanmakufuEngineName` in `managed/Danmakufu.Sdk/Sdk/Sdk.targets`, the project template (`template.json`, `launch.json`, `MyScript.csproj`, `README.md`), `tools/collision_bench.ps1`, `game/readme.txt`, comments in `GameSystem.cs` and `system.lua`, and 18 documentation pages. Rename `th_dnh_sx.ico` as well.

In ReMPP, ReRSS, ReBoSM, ReHSoB and ReSoHW: `processName` in `.vscode/launch.json`, plus comments in the project file and `README.md`. **None of those folders is a git repository**, so copy them before editing.

**NuGet trap:** the engine name and the API are inside the `Danmakufu.Sdk` and `Danmakufu.Host` packages, and NuGet keeps using its cached copy of a version it has seen. After building, delete `danmakufu.sdk/1.0.0` and `danmakufu.host/1.0.0` from the global packages folder and run `dotnet build-server shutdown`, or the games build against the old API and look for the old executable.

## Stage 9: the Pitchfork Layout

Added while the plan was carried out. The repository follows the [Pitchfork Layout](https://github.com/vector-of-bool/pitchfork) (PFL, the WG21 proposal "cxx-pflR1"). It replaces recommendation 2 above ("`managed/` stays where it is") and the `include/` folders that stage 2 kept.

### What the layout asks for, and the choices made

| Rule of the layout | Here |
| --- | --- |
| `src/` with *merged* headers, or `src/` and `include/`, or `libs/` | `src/`, merged: a header sits beside its source. Nothing outside the repository compiles against the C++ code, so it has no public headers, and `libs/` would exclude `src/`. |
| Folders follow namespaces, starting with the outermost | `src/danmakufu/`; `danmakufu::stage` is in `src/danmakufu/stage/` |
| No source file directly in `src/`; no other files below it | the `CMakeLists.txt` files below `src/` become `src/CMakeLists.txt` and `src/<library>.cmake` |
| Only the named folders in the root | see the next table |
| `LICENSE` is plain text | `LICENSE.md` becomes `LICENSE` |
| Tests can be turned off | `DNH_BUILD_TESTS` does this already |
| Language bindings are a submodule in `extras/` | `managed/` becomes `extras/dotnet/` |

### The root

| Now | Then |
| --- | --- |
| `game/` | `data/game/` |
| `managed/Danmakufu.{Host,Sdk,Analyzers,Analyzers.CodeFixes,ApiReference}` | `extras/dotnet/src/` |
| `managed/*.Tests` | `extras/dotnet/tests/` |
| `managed/Samples` | `extras/dotnet/examples/` |
| `managed/Templates` | `extras/dotnet/data/templates/` |
| `managed/Danmakufu.slnx`, `Danmakufu.Version.props` | `extras/dotnet/` |
| `cmake/` | `tools/cmake/` |
| `vcpkg-ports/`, `vcpkg-triplets/` | `tools/vcpkg/ports/`, `tools/vcpkg/triplets/` |
| `Version.hpp.in`, `DnhExecutor.rc.in` | the root of `src/` |
| the executable's icon | `data/icons/` |
| `docs/`, `tests/`, `tools/`, `external/`, `build/` | unchanged |

The sample stages in `game/script` stay with the game folder: they are shipped in it, and `.luaurc` finds the types beside them.

### `src/danmakufu/`

| Now | Then |
| --- | --- |
| `src/Core`, `Archive`, `Configuration`, `Input`, `Windowing`, `Main` (sources and `include/<Name>/`) | `core/`, `archive/`, `configuration/`, `input/`, `windowing/`, `main/` |
| `src/ScriptCore`, `src/ScriptLuau` | `script_core/`, `luau/` |
| `src/BulletProgram` (`danmakufu::bullet`) | `bullet/` |
| `src/Apps/{Executor,Config,Archiver}` | `apps/executor/`, `apps/config/`, `apps/archiver/` |
| `src/Engine/Stage`, `Geometry` | `stage/`, `geometry/`: their namespaces |
| `src/Engine/Objects` (`danmakufu::script`) | `script/` |
| `src/Engine/Scripting/Interop` (`danmakufu::interop`) | `interop/` |
| the other folders of `src/Engine` | the same name in lower case: `graphics/`, `text/`, `audio/`, `assets/`, `file/`, `scene/`, `scripting/`, `utility/`, `debug_ui/` |
| files directly in `src/Engine` | `src/danmakufu/` |

`src/Engine/Input` and `src/Input` meet in `input/`; so would two files of one name, so the script that moves them stops on a collision. File names stay as they are.

Every include of our own is written from `src/`: `#include "danmakufu/stage/StageController.hpp"`. `src/` is the only include folder of our own targets.

### Where it does not follow the layout

- Several libraries share the one source tree (PFL recommends one per tree). They exist to keep the tests' link small and have no users of their own; `libs/` would be the alternative and needs one `src/` for each.
- Some folders are finer than the namespaces: `graphics/` and `text/` declare in `danmakufu`, not in a namespace of their own. Renaming those namespaces would touch every line that uses them for no gain.

### Order and traps

1. `src/`, in one commit: every include changes with the moves.
2. `managed/` to `extras/dotnet/`: relative paths in the project files, `Danmakufu.slnx`, `ApiReferenceGenerator.FindRepoRoot`, the analyzer tests, CMake, CI.
3. `game/` to `data/game/`: `GameFolder.cmake`, tests, tools, CI, the documentation's links. **The shipped folder does not change**, only where it is copied from.
4. `cmake/`, vcpkg folders, `LICENSE`, icon. The CI cache key and `vcpkg-configuration.json` name the vcpkg folders; a changed path may make vcpkg check every package again.

Case matters on Linux: `git mv Core core` needs a real move on Windows, and a wrong-case include only fails in CI. `tools/check_includes.py` therefore also fails on an include whose case differs from the file's.

## Checks

After every commit:

1. Build `mingw-debug` with `DNH_ENABLE_DOTNET=ON`.
2. `ctest -j 4` in that tree: native tests, `interop_bindings`, `luau_types`, the replays in both languages, every stage test. Compare passed, failed and skipped with the stage 0 list.
3. `dotnet test` for `Danmakufu.Host.Tests` and `Danmakufu.Analyzers.Tests`.
4. `git diff --stat before-restructuring -- "tests/**/*.expected.json"` shows renames only.

At the end of every stage:

5. Build `msvc-debug`. It rejects some incomplete types that clang accepts, which matters for stages 4 to 6.
6. Push and let CI run on all four platforms. Linux and macOS are where a wrong-case include first fails.
7. Start one stage in the game, and build and start one sibling game (ReMPP) against the new `build/mingw-debug/bin`.
8. After stages 1 and 2: build the documentation site with `--strict`, which fails on broken links.

Use `git mv`, and keep moves and edits in one commit only where the build needs it, so `git log --follow` still works.

## Left out

- **`Stg_` and `Dnh_` native functions.** Scripts are told to use the library instead of calling them, and renaming 500-odd functions would improve nothing a script author sees.
- **Type and member names of the script API**, such as `StgObject` and `DS`. Stage 7 moves types; it renames none.
- **Runtime paths** such as `script/default_system` and `script/player/default_player`.
- **The insides of `BulletProgram`, `ScriptCore`, `ScriptLuau`, `Archive`, `Windowing`.** Their borders are already clean. (Stage 4 does put `Core`, `Input` and `Configuration` in the namespace.)
- **The copies of `MagicCircle`.** That was a decision, not an accident.
