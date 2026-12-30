---
id: DOC-080
title: "CMake presets, options and targets"
type: reference
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: []
---

<!-- page: DOC-080 -->
# CMake presets, options and targets

> **Developer scope.** For people who build the engine.

CMake 3.28 or newer, with `VCPKG_ROOT` set. How to build: [Building](https://github.com/nthung-2k5/Touhou-Danmakufu-ph3cs#building).

## Presets

Each builds into `build/<preset>`. The build presets have the same names.

| Preset | Platform | Compiler | Triplet |
| --- | --- | --- | --- |
| `mingw-debug`, `mingw-release` | Windows | LLVM-MinGW in `C:\LLVM-MinGW` | `x64-mingw-clang-static` |
| `msvc-debug`, `msvc-release` | Windows, from a developer prompt | MSVC, Ninja | `x64-windows-static-md` |
| `msvc-x64` | Windows | Visual Studio 2026 project files; build presets `msvc-x64-debug`, `msvc-x64-release` | `x64-windows-static-md` |
| `linux-debug`, `linux-release` | Linux | the default one; GCC 14 or newer | `x64-linux` |
| `macos-debug`, `macos-release` | macOS, Apple silicon | give it: Homebrew's LLVM | `arm64-osx` |

The test presets have the same names, without `msvc-x64`. They leave out tests with the label `gpu`.

## Build folders made before the restructuring

A build folder configured before 2026-12-30 stops with `Unknown CMake command "CPMAddPackage"`, because it remembers where CPM used to be. It also keeps the old name of the
program. Configure it once like this:

```
cmake --preset mingw-debug -U CPM_DIRECTORY -U CPM_VERSION -U DNH_EXECUTOR_NAME
```

## Cache options

| Option | Type | Default | What it does |
| --- | --- | --- | --- |
| `DNH_ENABLE_DOTNET` | bool | **`OFF`** | builds the C# backend; needs the .NET 11 SDK. **Without it the engine runs no `.dll` scripts** |
| `DNH_BUILD_TESTS` | bool | `ON` | builds the tests and `LuauTypesCheck` |
| `DNH_GAME_ASSETS_DIR` | path | `game-assets/` in the repository | files copied into the game folder on every build, if the folder exists when you configure |
| `DNH_EXECUTOR_NAME` | string | `th_dnh_ph3cs` | the name of the engine's program |
| `GAME_VERSION_STRING` | string | the project's version | the version shown |
| `PROJECT_VERSION_VARIANT` | string | `100` | part of the version of `config.dat` and archives. Another value makes them unreadable for other builds |

```powershell
cmake --preset mingw-debug -DDNH_ENABLE_DOTNET=ON
```

To keep downloaded sources for all build folders, set the environment variable `CPM_SOURCE_CACHE` to a folder.

## Libraries

All are static, except `DnhMain`.

| Target | Folder | What is in it | Uses |
| --- | --- | --- | --- |
| `DnhCore` | `src/danmakufu/core` | types, log, paths, streams, maths | |
| `DnhBulletProgram` | `src/danmakufu/bullet` | compiler and interpreter of bullet programs | the standard library only |
| `DnhArchive::Reader`, `DnhArchive::Writer` | `src/danmakufu/archive` | `.dat` archives; the engine links only the reader | Core |
| `DnhConfiguration` | `src/danmakufu/configuration` | `config.dat`, `th_dnh.def` | Core |
| `DnhInput` | `src/danmakufu/input` | keyboard, controller, replayed keys | Core |
| `DnhWindowing` | `src/danmakufu/windowing` | the window, OpenGL, ImGui | Core |
| `DnhScriptCore` | `src/danmakufu/script_core` | tasks, stage runner, replay files, file rules | Core |
| `DnhScriptLuau` | `src/danmakufu/luau` | the Luau runtime | ScriptCore |
| `DnhMain` | `src/danmakufu/main` | the `main` function and application class (an object library) | Core |
| `DnhEngine` | `src/danmakufu` | the engine itself, everything but its `Application` | all of the above |

## Executables and their output names

| Target | File | Goes to |
| --- | --- | --- |
| `DnhExecutor` | `th_dnh_ph3cs` | `<build>/bin` |
| `DnhConfig` | `config` | `<build>/bin` |
| `FileArchiver` | `FileArchiver` | `<build>/bin` |
| `DnhTests` | `DnhTests` | `<build>/tests` |
| `LuauTypesCheck` | `LuauTypesCheck` | `<build>/tests` |

`<build>/bin` is a complete game folder.

## Custom targets

| Target | When | What it does |
| --- | --- | --- |
| `game_files` | with every build of `DnhExecutor` | copies `game-assets/` and `data/game/` beside the program |
| `dotnet_host` | with `DNH_ENABLE_DOTNET` | runs `dotnet build` for Coral, `Danmakufu.Host`, the samples, the default player and ExRumia |
