#pragma once

// Marks a function the managed scripts call. The executor exports a plain C ABI that managed/Danmakufu.Host/*.cs
// resolves through P/Invoke (NativeLibrary.GetMainProgramHandle(), not an import library). On Windows that is an
// ordinary __declspec(dllexport) - an EXE can export symbols the way a DLL does. Elsewhere the symbol has to be in the
// dynamic symbol table, which needs the executable linked with -rdynamic (see source/DnhExecutor/CMakeLists.txt) as
// well as the visibility attribute here.
#if defined(_WIN32)
#define DNH_INTEROP_API extern "C" __declspec(dllexport)
#else
#define DNH_INTEROP_API extern "C" __attribute__((visibility("default")))
#endif
