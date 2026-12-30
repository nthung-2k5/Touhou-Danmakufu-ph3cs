---
id: DOC-072
title: "How the engine is put together"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/frame-lifecycle.md]
related: [rendering.md, asset-loading.md, stage-simulation.md, luau-runtime.md, bullet-program-vm.md]
---

<!-- page: DOC-072 -->
# How the engine is put together

> **Developer scope.** This explains the engine's own code. A script author does not need it.

## Folders

The repository follows the [Pitchfork Layout](https://github.com/vector-of-bool/pitchfork).

| Folder | What is there |
| --- | --- |
| `src/danmakufu/` | all C++ code. The folders follow the namespaces: `danmakufu::stage` is in `src/danmakufu/stage/`. A header is beside its source |
| `src/*.cmake` | one file per library or program, with the list of its sources |
| `data/game/` | what is copied into the game's folder: the Luau library, the bundled scripts, the pictures of the engine |
| `data/icons/` | the program's icon |
| `extras/dotnet/` | the C# half: the API and its tools (`src/`), tests, example scripts, the project template (`data/templates/`) |
| `tests/` | the C++ tests, the test stages, replays and sheets |
| `tools/` | scripts for work on the repository, the CMake modules (`cmake/`), ports and triplets for vcpkg (`vcpkg/`) |
| `external/` | code of others |
| `docs/` | this documentation |

An `#include` of the project's own files starts at `src/`: `#include "danmakufu/stage/StageController.hpp"`. The test `include_directions` refuses one that is written
otherwise, and one that points from a lower layer to a higher one. The rules are in `tools/check_includes.py`.

## Libraries and executables

The repository makes three programs: the engine, a configuration tool and an archive tool. They share code, so most of it is in small static libraries.

```mermaid
graph TD
  Exe["DnhExecutor<br/>(th_dnh_ph3cs)"] --> Engine[DnhEngine]
  Exe --> Main[DnhMain]
  Tests[DnhTests] --> Engine
  Config["DnhConfig (config)"] --> Main
  Config --> Win
  Config --> Conf
  Config --> Input
  Arch[FileArchiver] --> Main
  Arch --> Win
  Arch --> Writer[DnhArchive::Writer]
  Engine --> Win[DnhWindowing]
  Engine --> Conf[DnhConfiguration]
  Engine --> Input[DnhInput]
  Engine --> Reader[DnhArchive::Reader]
  Engine --> Luau[DnhScriptLuau]
  Engine --> BP[DnhBulletProgram]
  Luau --> SC[DnhScriptCore]
  Win --> Core[DnhCore]
  Conf --> Core
  Input --> Core
  Reader --> Core
  Writer --> Core
  SC --> Core
```

Two of these borders are there for testing. `DnhScriptCore` holds the logic whose exact order replays depend on, and knows neither a window nor a language, so tests
drive it with a fake stage. And `DnhEngine` is a library rather than part of the program, so that the test program can link it.

`DnhBulletProgram` stands apart: it does not even use `DnhCore`. [Its page](bullet-program-vm.md) says why.

## The Engine and its parts

While a window is open there is one object of class `Engine`. It owns everything that lives as long as the window: the files, the frame clock, the graphics, the
scripts, the scenes. Nothing else of that size is global. Code anywhere reaches it with `engine()`, because the functions scripts call are plain C functions that
get no context.

Two things are *not* its parts: the configuration and the input. The configuration tool uses them too, and they are read before there is a window.

At any time one *scene* is active: the title, the script list, a package's start, a stage, or a replay test. The scene decides what a frame does.

## Why the order of construction matters

```text
 made first                                                                    destroyed last
   1  FileManager          files and archives
   2  FpsController        the frame clock
   3  Graphics             OpenGL state, the asset managers, render targets
   4  FrameRenderer        draws a frame
   5  ScriptErrorOverlay   the error panel
   6  ScriptWorld          what scripts made: the stage, objects, sounds
   7  ScriptHost           the script runtimes
   8  MouseSteering
   9  SceneManager         title, script list, stage ...
 made last                                                                     destroyed first
```

Each part may use the ones above it while it is made, and still may while it is destroyed. So the order is a list of who needs whom. The script world is made before
the runtimes, for example, because a runtime that shuts down makes its scripts let go of their objects, and these must still be there.

> **Parts are destroyed in reverse order, while the OpenGL context is still alive.** Textures and shaders free graphics memory when they go. Without a context that
> memory would be lost without a word. So `Application::finalize` destroys the `Engine` before the window. A global variable that holds a texture breaks this rule,
> since it outlives both.

## Two script backends behind one host

Scenes do not know in which language a script is written. They talk to `ScriptHost`, which passes each call to the *backend* that takes the file: `.lua` and `.luau`
to Luau, `.dll` to .NET. A backend can load a script, tick it, unload it, and list the scripts in a folder.

```mermaid
graph LR
  Scene --> Host[ScriptHost]
  Host --> L[LuauBackend] --> LR[DnhScriptLuau]
  Host --> D[DotNetBackend] --> C[Coral] --> H[Danmakufu.Host.dll]
  LR --> I["Interop functions (C)"]
  H --> I
  I --> W[ScriptWorld]
```

Both languages reach the engine through the same C functions, whose bindings [are generated](add-engine-function.md). That keeps the two equal, and it is
the reason that these functions take only numbers and strings.

A stage and its player run in the same backend. They share events and the player object, and nothing translates between the languages.

> **All calls to a backend are on the main thread, except `enumerateScripts`.** The script list reads folders on a worker thread, so that the menu does not freeze.
> That function may read files only, and must touch nothing that the others use.

If .NET is missing, its backend fails to start, and that is logged. The engine goes on with Luau alone.

## Hot reload

The stage scene looks once a second whether a file that belongs to the running scripts has a new date. If so, it starts the stage again from the beginning, with the
new code.

It does not try to patch a running stage. Half of the state would come from the old code and half from the new, and no replay could reproduce that. A stage
is short, and starting again is honest. The backends make it possible in different ways: Luau reads source files anyway, while a C# assembly has to
be [unloaded](../csharp/hosting.md#one-load-context-per-script), and is read from memory so that the compiler can overwrite the file.

From here: [a frame on the screen](rendering.md), [assets](asset-loading.md), [the stage](stage-simulation.md), [Luau](luau-runtime.md),
[C#](../csharp/hosting.md).
