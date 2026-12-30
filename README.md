<!-- page: DOC-090 -->
# Touhou Danmakufu ph3cs

<!-- TODO(visual): a screenshot of a stage, for example ExRumia's first spell card -->

# WARNING: It's not finished yet. It builds on Windows (MinGW and MSVC), Linux and macOS, and CI builds and tests it on all four, in Debug and Release, but expect rough edges.
# SECOND WARNING: This project is heavily AI-assisted (written with coding agents under human direction and automated tests). If that's not your thing, you can exit now.

## What this is

An engine for bullet hell games in the style of Touhou, and for the scripts that make them. You write stages, bosses and players in C# or Luau; the engine moves and draws the bullets.

Don't ask what the "cs" stands for, I don't even know myself. It's just a name.

This is a derivative of Touhou Danmakufu ph3sx, which itself is a derivative of Touhou Danmakufu ph3.

## Why it exists

- **Cross-platform support.** ph3sx is Windows-only, and I want to be able to run it on Linux and macOS too.
- **Modern codebase.** Danmakufu is basically a palimpsest of old code, with new code being added on top of it without much refactoring throughout 20 years. I want to clean it up and make it more maintainable.
- **C# scripting.** DNH scripts are a pain to write, and I want to be able to write them in a modern, typed language with an editor that completes the API, instead. Scripts are written in C# on .NET 11, with Luau as a lighter second choice.
- **Better performance.** ph3sx is already optimized, but I want to see how much more I can squeeze out of it with a complete rewrite in C++.

## What changed since ph3sx
- Full modernization. The engine is in C++ from 98 to 20, while this project builds with C++ 23. This allows for better performance and more modern features.
- New .dat archive format.
- Move from native Windows APIs to cross-platform alternatives, more specifically:
  - Windowing + Input: Windows native Win32 API and DirectInput → SDL3
  - Rendering: DirectX 9 → OpenGL 4.6
  - Audio: DirectSound → SDL3_mixer
  - Scripting: Custom DNH scripting language → C# on .NET 11, compiled to a `.dll` per script and hosted in the engine through [Coral](https://github.com/StudioCherno/Coral), with tasks written as coroutines over a C# 15 union (see [Getting started with C#](docs/scripting/csharp/getting-started.md)). Luau is the secondary backend: scripts loaded from source, each in its own sandbox, run as coroutines driven by the engine (see [Getting started with Luau](docs/scripting/luau/getting-started.md)). The [scripting documentation](docs/scripting/README.md) covers both.
  - File archiving: Custom .dat format → Custom .dat format with better encryption and compression
  - Compression: Zlib's DEFLATE algorithm → Zstd
  - Encryption: Custom XOR-based encryption → XChaCha20-Poly1305 AEAD encryption; the format is described in [File formats](docs/scripting/contributing/file-formats.md#archive-dat)
  - Project build system: Visual Studio solution files → CMake
  - Package management: Manual acquisition and linking of dependencies → vcpkg + CPM

## Status

**Played** on Windows, and on Fedora 43 under WSL with software OpenGL. **Only built and tested**, not played yet: Linux with a real graphics card, and macOS. C# stages have been played on Windows only.

- [x] Engine structure, `DnhConfig` and `FileArchiver` builds.
- [x] SDL3 window, keyboard and gamepad input.
- [x] OpenGL 4.6 core renderer (layered frame renderer, render-to-texture, 3D camera and fog, Assimp meshes).
- [x] SDL3_mixer audio.
- [x] C# scripting on .NET 11: each script is a `.dll` (a `dotnet new` template makes the project), loaded into its own collectible load context so a rebuild reloads it while the stage runs; the stage framework, the ExRumia stage and package and the default player are written in C#, and play the regression replay frame for frame like the Luau ones. See [Getting started with C#](docs/scripting/csharp/getting-started.md).
- [x] Luau scripting (secondary backend): scripts are plain `.lua` files with a header, listed without being run, each in a sandbox with a per-frame instruction budget and a memory limit; three levels of file access granted only by `th_dnh.def`.
- [x] Title, script select and player select screens, in the style of the original executor.
- [x] Script-free STG gameplay core (shots, enemies, items, player, intersections) driven from the scripts.
- [x] Stage framework, in C# (`Danmakufu.Host`) and as a Luau library (`script/stdlib`): default player and HUD, boss scenes, end scene, pause, transitions, replay screens, pattern shots, render-to-texture. The determinism-critical parts (task scheduler, stage runner, replay and common-data formats, trace) are C++.
- [x] Frame-exact replays for package scripts.
- [x] The ph3sx sample scripts, ExRumia (a stage and a whole package) and the default player, ported to Luau.
- [x] Builds on every platform: Windows with LLVM-MinGW (clang) and with MSVC, Linux (GCC 14+) and macOS (Apple silicon, Homebrew LLVM). The game has been played on Windows and on Fedora 43 (WSL2/WSLg, software OpenGL); on Linux with a real GPU and on macOS it builds and passes the tests but has not been played yet. See [Building](#building).
- [x] Automated tests: native (doctest), a check of the generated script bindings, a type check of the bundled Luau scripts against the editor definitions, and headless replay regressions for both backends. GitHub Actions builds all four platforms on every push and runs the tests that need no GL context there.
- [x] The old Danmakufu script VM is gone; the stage reports hits, grazes, items and bombs to scripts as [signals](docs/scripting/reference/stage-events.md) (`Events.Graze`, `Events.PlayerHit`, ...).
- [x] Script hot reload (save a script or a module while its stage runs, or press F5) and editor support for [luau-lsp](https://github.com/JohnnyMorganz/luau-lsp): completion, hover docs and type checking for the engine and the library. See the [scripting documentation](docs/scripting/README.md), including a guide to [porting `.dnh` scripts](docs/scripting/porting-from-dnh.md).
- [x] A game folder can start a package by itself (`package.scriptPath` in `th_dnh.def`).
- [x] The C# backend on every platform: CI builds it on all four and runs the managed host's tests (xUnit). C# stages have been played, and the C# replay test run, on Windows (MinGW) only so far.

## Links to scripting, building and testing

| I want to | Go to |
| --- | --- |
| write scripts | the [scripting documentation](docs/scripting/README.md) |
| build the engine | [Building](#building), and [CMake presets, options and targets](docs/scripting/contributing/cmake.md) |
| run the tests | [Tests](#tests), and [Run and update the tests](docs/scripting/contributing/tests.md) |
| work on the engine | [How the engine is put together](docs/scripting/contributing/architecture.md) |
| write documentation | [Write and check documentation](docs/scripting/contributing/write-docs.md) |

## Building

You need CMake 3.28+, Ninja, Python 3, a C++23 compiler and [vcpkg](https://vcpkg.io) with `VCPKG_ROOT` set. The first configure builds the vcpkg dependencies and takes a while. For C# scripts, add the .NET 11 SDK and `-DDNH_ENABLE_DOTNET=ON` (see [Getting started with C#](docs/scripting/csharp/getting-started.md#what-you-need)).

| Platform | Preset | Notes |
| --- | --- | --- |
| Windows, LLVM-MinGW (clang 23) | `mingw-debug`, `mingw-release` | expects [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) (the `ucrt-x86_64` build) unpacked to `C:\LLVM-MinGW`; CI pins the release it uses in `.github/workflows/ci.yml` |
| Windows, MSVC | `msvc-debug`, `msvc-release` | run from a Visual Studio x64 developer prompt |
| Linux (GCC 14+) | `linux-debug`, `linux-release` | needs SDL3's development packages; see [Linux](#linux) |
| macOS (Apple silicon) | `macos-debug`, `macos-release` | needs Homebrew's LLVM; see [macOS](#macos) |

```
cmake --preset mingw-debug
cmake --build --preset mingw-debug
```

The game lands in `<build tree>/bin` (`build/mingw-debug/bin`), with its game files and scripts copied beside it. On Windows the executables need nothing but Windows' own DLLs (and the Visual C++ runtime with MSVC).

The ph3sx assets the bundled scripts and tests use (`script/default_system`, the ExRumia and default player pictures) are not in this repository: put them in `game-assets/`, laid out like the game folder, and every build copies them in.

### Linux

On Ubuntu, install the packages listed in [the CI workflow](.github/workflows/ci.yml). The renderer needs OpenGL 4.6: under WSLg, set `MESA_GL_VERSION_OVERRIDE=4.6 MESA_GLSL_VERSION_OVERRIDE=460`.

### macOS

Xcode's libc++ is missing some C++23 parts, so the engine builds with Homebrew's LLVM:

```
brew install ninja cmake autoconf automake autoconf-archive libtool pkg-config nasm llvm
LLVM_ROOT=$(brew --prefix llvm)
cmake --preset macos-debug -DCMAKE_C_COMPILER="$LLVM_ROOT/bin/clang" -DCMAKE_CXX_COMPILER="$LLVM_ROOT/bin/clang++" \
  -DCMAKE_CXX_FLAGS="-D_LIBCPP_DISABLE_AVAILABILITY" \
  -DCMAKE_EXE_LINKER_FLAGS="-L$LLVM_ROOT/lib/c++ -L$LLVM_ROOT/lib/unwind -lunwind -Wl,-rpath,$LLVM_ROOT/lib/c++"
cmake --build --preset macos-debug
```

### Tests

```
ctest --preset mingw-debug                 # what CI runs: everything that needs no window
ctest --test-dir build/mingw-debug         # also the replay regression tests (need the game-assets)
dotnet test extras/dotnet/tests/Danmakufu.Host.Tests   # the C# host's tests
```

The replay tests play `tests/replays/exrumia_synthetic.rpy` through the game (in Luau, and in C# with the .NET backend) and compare the result with a recorded report, so any change to gameplay shows up. A second run of the same replay keeps the player invincible so that it reaches Rumia's first spell card. More: [Run and update the tests](docs/scripting/contributing/tests.md).

## Original ph3sx README:

A modified version of Touhou Danmakufu ph3 geared towards optimization and availability of more complex features.<br>
DnhViewer is not provided nor supported.

Not guaranteed to not randomly crash. Report crashes and bugs [in the "Issues" page](https://github.com/Natashi/Touhou-Danmakufu-ph3sx-2/issues), or [the ph3sx Discord server](https://discord.gg/f9KFujKGEx).<br>
Not fully backwards-compatible with vanilla ph3. Replays files, saved common data files, and .dat archives for vanilla ph3 can't be used for ph3sx, and vice versa.

Originally made to be used for Sapphire Panlogism and Treasure Castle Labyrinth.

## Notable Features:
- Much better performance overall.
- Numerous additions to the scripting language.
- New script functions and features.
- Complete overhaul of the .dat archive format, with better encryption and compression.
  - ***Can't be cracked with regular extractors!***

------------------------------------

### Special Thanks:
- **WishMakers** - Mainly for providing a non-broken reference point with his Woo repository. Slightly-less-mainly for that one pull request I never acted upon.
- **Naudiz** - For subjecting me to a myriad of unspeakable acts of torture with his near-hourly bug reports and feature requests, and an emotional support dog/wolf/spyrogyra/whateverthefuckhisspeciesis.

### Related Repositories:
- <https://github.com/james7132/Danmakufu-ph3>
  - Copy of the original ph3 source code.
- <https://github.com/WishMakers0/Danmakufu-Woo-Edition>
  - WishMaker's Danmakufu ph3.5 Woo Edition. Offers performance boost while being backwards compatible with vanilla ph3.
- <https://github.com/nazjun/Touhou-Danmakufu-ph3sx-zlabel>
  - A fork of ph3sx maintained by [Naudiz](https://github.com/nazjun) and [NicholasLogan](https://github.com/NicholasLogan).
- <https://github.com/Demonese/Touhou-Danmakufu-ph3sx-cmake>
  - A CMake build system for ph3sx created by [Demonese](https://github.com/Demonese), for automating the acquisition of required libraries and the generation of project files for other build systems than VS2019.

*Note: The "-2" part in "ph3sx-2" doesn't mean anything, just that this current repo is actually a re-upload of the original ph3sx repo that I had to make private for security reasons.*
