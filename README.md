# Touhou Danmakufu ph3cs

# WARNING: It's not finished yet. It builds and runs on Windows (MinGW) and, in the testing so far, on Linux (Fedora under WSLg), but expect rough edges. macOS doesn't build yet.
# SECOND WARNING: This project is a supervised vibe-coding project. If you don't like it, you can exit now.

Don't ask what the "cs" stands for, I don't even know myself. It's just a name.

This is a derivative of Touhou Danmakufu ph3sx, which itself is a derivative of Touhou Danmakufu ph3.

## Okay, but why?

- **Cross-platform support.** ph3sx is Windows-only, and I want to be able to run it on Linux and maybe even macOS.
- **Modern codebase.** Danmakufu is basically a palimpsest of old code, with new code being added on top of it without much refactoring throughout 20 years. I want to clean it up and make it more maintainable.
- **C# scripting.** DNH scripts are a pain to write, and I want to be able to write them in C# instead.
- **Better performance.** ph3sx is already optimized, but I want to see how much more I can squeeze out of it with a complete rewrite in C++ and C#.

## What changed since ph3sx
- Full modernization. The engine is in C++ from 98 to 20, while this project builds with C++ 23. This allows for better performance and more modern features.
- New .dat archive format. Try to crack it with regular extractors, I dare you.
- Move from native Windows APIs to cross-platform alternatives, more specifically:
  - Windowing + Input: Windows native Win32 API and DirectInput → SDL3
  - Rendering: DirectX 9 → OpenGL 4.6
  - Audio: DirectSound → SDL3_mixer
  - Scripting: Custom DNH scripting language → precompiled C# script assemblies, hosted in-process on .NET 10 (hostfxr + a collectible `AssemblyLoadContext` per script)
  - File archiving: Custom .dat format → Custom .dat format with better encryption and compression
  - Compression: Zlib's DEFLATE algorithm → Zstd
  - Encryption: Custom XOR-based encryption → ChaCha20-Poly1305 AEAD encryption
  - Project build system: Visual Studio solution files → CMake
  - Package management: Manual acquisition and linking of dependencies → vcpkg + CPM
## What's the current status?
- [x] Engine structure, `DnhConfig` and `FileArchiver` builds.
- [x] SDL3 window, keyboard and gamepad input.
- [x] OpenGL 4.6 core renderer (layered frame renderer, render-to-texture, 3D camera and fog, Assimp meshes).
- [x] SDL3_mixer audio.
- [x] .NET 10 script hosting; scripts are C# classes marked with `[Script(...)]`, and are listed without being loaded.
- [x] Title, script select and player select screens, in the style of the original executor.
- [x] Script-free STG gameplay core (shots, enemies, items, player, intersections) driven from C#.
- [x] Stage framework in C#: default player and HUD, boss scenes, magic circle, end scene.
- [x] Frame-exact replays for package scripts.
- [x] The ph3sx sample scripts, ExRumia and the default player, ported to C#.
- [x] Linux build: builds, passes the native and managed tests and plays the ExRumia replay on Fedora 43 (WSL2/WSLg, software OpenGL). Not tried on other distributions or a real GPU; see [Linux](#linux).
- [ ] macOS build.
- [x] Automated tests: native (doctest), managed (xUnit) and a headless replay regression. CI is configured for Windows but has not run on a hosted runner yet.
- [x] The old Danmakufu script VM is gone; the stage reports hits, grazes, items and bombs to C# scripts through a typed event queue (`StageEventHandler`).
- [x] Script hot reload (rebuild a script while its stage runs, or press F5) and a `dotnet new danmakufu-script` project template. See the [scripting documentation](docs/scripting/README.md), including a guide to porting `.dnh` scripts.

## Building
Windows with MinGW and Linux are known to work; macOS is not tried. The Windows instructions come first, the Linux ones are [below](#linux).

Requirements:
- A C++23 compiler (GCC 16 via MinGW was used), CMake 3.28+ and Ninja.
- [vcpkg](https://vcpkg.io), with the `x64-mingw-static` triplet. Pass `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-mingw-static`. The first configure builds SDL3 and the other vcpkg dependencies and takes a while.
- The .NET 10 SDK. `dotnet build` of the managed projects is part of the CMake build, and a .NET 10 runtime is needed to run the game.
- Python 3. glad2 is generated at configure time, and a private venv with `jinja2` is created in the build tree if yours lacks it.

```
cmake -S . -B build/mingw -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-mingw-static
cmake --build build/mingw
```

Executables land in `bin_th_dnh/`. The sample scripts expect their images, sounds and models under `bin_th_dnh/script/`. Those assets come from the ph3sx distribution and are not part of this repository.

### Linux

Verified on Fedora 43 (GCC 15) inside WSL2 with WSLg. You need:
- GCC 14 or newer (or a Clang with C++23 library support), CMake 3.28+, Ninja, Python 3, git.
- [vcpkg](https://vcpkg.io) (`VCPKG_ROOT` set), with the `x64-linux` triplet. The presets use it. The first configure builds SDL3 and the other dependencies, which takes a long time (about 45 packages).
- The .NET 10 SDK **with the apphost pack** (Fedora: `dotnet-sdk-10.0` and `dotnet-apphost-pack-10.0`; the pack has the native hosting library the executor links).
- The development packages SDL3 needs, and what some vcpkg ports need to build. On Fedora: X11 and Wayland (`libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXi-devel libXfixes-devel libXScrnSaver-devel libXtst-devel libXrender-devel libXinerama-devel libxkbcommon-devel wayland-devel wayland-protocols-devel libdecor-devel`), OpenGL (`mesa-libGL-devel mesa-libEGL-devel mesa-libGLU-devel mesa-libgbm-devel libdrm-devel`), audio (`alsa-lib-devel pulseaudio-libs-devel pipewire-devel`), and `dbus-devel systemd-devel libusb1-devel autoconf automake autoconf-archive libtool bison flex nasm perl-IPC-Cmd perl-FindBin`. Install a font with Japanese glyphs (`google-noto-sans-cjk-fonts`) for the text.

```
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug          # native and interop tests; the gpu-labelled replay test is excluded
```

Things to know on Linux:
- The renderer needs an **OpenGL 4.6 core** context. On WSLg the driver reports a lower version unless you set `MESA_GL_VERSION_OVERRIDE=4.6 MESA_GLSL_VERSION_OVERRIDE=460` (it then renders with Mesa's software rasteriser, llvmpipe, at a few frames per second). A machine with a real driver does not need the override.
- File names are case sensitive there. Scripts written on Windows often get the case or the slashes of a path wrong, so the engine accepts `\` and finds a file whose name differs only by case, logging a warning each time.
- The presets tell CMake to ignore the system zlib config in `/usr/lib64/cmake/ZLIB`: distribution zlib-ng packages ship one that clashes with vcpkg's zlib.
- The ph3sx assets (`script/`, `resource/`) are not part of this repository; copy them next to the executable like on Windows.
- Hosted CI has a `linux-gcc` job, but it has never run on a hosted runner.

### Running without a .NET install

`cmake --build build/mingw --target bundle_dotnet_runtime` copies the .NET runtime into `bin_th_dnh/dotnet/`. When that folder
exists the executor uses it instead of the system's runtime, so the game folder can be copied to a machine without .NET.

### Tests

```
ctest --test-dir build/mingw          # native unit tests, plus the replay regression test
ctest --test-dir build/mingw -LE gpu   # without anything that needs a GL context (what CI runs)
dotnet test managed/Danmakufu.Host.Tests
```

`replay_regression` plays `tests/replays/exrumia_synthetic.rpy` back through the real executor (`th_dnh_ph3sx --replay-test <rpy> --script <dll> --type <class>`) and compares the trace it writes with `tests/replays/exrumia_synthetic.expected.json`. A stage is deterministic given its seed and keys, so any change to gameplay shows up as a different hash. It skips itself when the script DLLs and assets are not under `bin_th_dnh/script/`. Run it from a normal terminal, not a git-bash session, so the window can open.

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
