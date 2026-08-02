# Touhou Danmakufu ph3cs

# WARNING: It's not finished yet. Don't even try to build it. You have been warned.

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
  - Rendering: DirectX 9 → SDL GPU (which runs DX12/Vulkan/Metal in the back)
  - Audio: DirectSound → miniaudio
  - Scripting: Custom DNH scripting language → C# with Roslyn Scripting API
  - File archiving: Custom .dat format → Custom .dat format with better encryption and compression
  - Compression: Zlib's DEFLATE algorithm → Zstd
  - Encryption: Custom XOR-based encryption → ChaCha20-Poly1305 AEAD encryption
  - Project build system: Visual Studio solution files → CMake
  - Package management: Manual acquisition and linking of dependencies → vcpkg + CPM
## What's the current status?
- [x] Basic engine structure.
- [x] DnhConfig build.
- [x] FileArchiver build.
- [x] Basic SDL window and input handling.
- [ ] Basic SDL GPU rendering.
- [ ] Basic miniaudio integration.
- [ ] Basic C# scripting integration with Roslyn.
- [ ] DnhExecutor build and integration with the scripting engine.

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
