// source/GcLib/prelude.ixx
// C++23 module interface for the engine prelude.
//
// New code should use:   import prelude;
// Legacy code still uses: #include "pch.h"
//
// Migration strategy:
//   - Platform/DirectX/third-party headers that are not yet modularised live in
//     the global module fragment (before `export module prelude`).  They are
//     included the old-fashioned way and their names are not automatically
//     exported, but they are available to any translation unit that also
//     includes the same headers or reaches them via pch.h.
//   - The C++ Standard Library is consumed via `import std;` (C++23 §15.8).
//   - `export { using namespace types; }` makes the Rust-style aliases available
//     to every importer of this module without an extra `using` statement.
//
// Third-party headers that contain macros or implementation details are left in
// pch.h until each migration phase replaces them:
//   Phase 2  — miniaudio replaces dsound.h / vorbis headers
//   Phase 3  — SDL3 replaces windows.h windowing surface + dinput.h
//   Phase 4  — glbinding replaces d3d9.h / d3dx9.h
//   Phase 1  — zstd replaces zlib.h

module;     // ← global module fragment: pre-module #includes go here

// -----------------------------------------------------------------------
// Suppress Windows header noise
// -----------------------------------------------------------------------
#define NOMINMAX
#define NOSOUND
#define WIN32_LEAN_AND_MEAN
#define STRICT 1
#define WINVER        0x0601   // Windows 7
#define _WIN32_WINNT  0x0601

#pragma warning(push, 1)

#include <windows.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")

// DirectX 9  (removed in Phase 3/4)
#define D3D_OVERLOADS
#include <d3d9.h>
#include <d3dx9.h>
#include <DxErr.h>
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "dxerr.lib")
#ifdef _DEBUG
#  pragma comment(lib, "d3dx9d.lib")
#else
#  pragma comment(lib, "d3dx9.lib")
#endif

#pragma warning(pop)

// -----------------------------------------------------------------------
// Module declaration
// -----------------------------------------------------------------------
export module prelude;

// Import the entire C++23 Standard Library as a named module.
// MSVC: requires /std:c++23 (or /std:c++latest) and the std module
// pre-built (done automatically by CMake 3.28+ with Visual Studio).
import std;

// -----------------------------------------------------------------------
// Engine types header — bring in Rust-style aliases
// -----------------------------------------------------------------------
#include "Types.hpp"    // types::i8, Vec<T>, Arc<T>, …

// -----------------------------------------------------------------------
// Exports
// -----------------------------------------------------------------------
export {
    // Rust-style type aliases defined in Types.hpp
    using namespace types;

    // std::filesystem convenience alias used across the engine
    namespace stdfs = std::filesystem;
    using path_t = stdfs::path;

    // Chrono alias
    namespace stdch = std::chrono;
}
