# cmake/GcLibSources.cmake
# Defines source-file list variables used by all three executable targets.
# Each variable is a list of paths relative to CMAKE_SOURCE_DIR.
#
# Usage in a target CMakeLists.txt:
#   target_sources(MyTarget PRIVATE ${GCLIB_GSTD_SOURCES} ${GCLIB_DIRECTX_SOURCES} ...)

set(_SRC "${CMAKE_SOURCE_DIR}/source/DnhExecutor")

# ---------------------------------------------------------------------------
# PCH header — used with target_precompile_headers() in each target.
# NOTE: pch.cpp is NOT added as a source in the CMake build; CMake generates
#       its own PCH compilation unit automatically.
# ---------------------------------------------------------------------------
set(GCLIB_PCH_HEADER "${_SRC}/GcLib/pch.h")

# ---------------------------------------------------------------------------
# gstd — platform-agnostic utility / scripting VM
# ---------------------------------------------------------------------------
set(GCLIB_GSTD_SOURCES
    "${_SRC}/GcLib/gstd/CpuInformation.cpp"
    "${_SRC}/GcLib/gstd/File.cpp"
    "${_SRC}/GcLib/gstd/FpsController.cpp"
    "${_SRC}/GcLib/gstd/GstdUtility.cpp"
    "${_SRC}/GcLib/gstd/Logger.cpp"
    "${_SRC}/GcLib/gstd/RandProvider.cpp"
    "${_SRC}/GcLib/gstd/ScriptClient.cpp"
    "${_SRC}/GcLib/gstd/Task.cpp"
    "${_SRC}/GcLib/gstd/Script/Parser.cpp"
    "${_SRC}/GcLib/gstd/Script/Script.cpp"
    "${_SRC}/GcLib/gstd/Script/ScriptFunction.cpp"
    "${_SRC}/GcLib/gstd/Script/ScriptLexer.cpp"
    "${_SRC}/GcLib/gstd/Script/Value.cpp"
    "${_SRC}/GcLib/gstd/Script/ValueVector.cpp"
)

# gstd subset used by DnhConfig (no scripting VM, no archive, no fps controller)
set(GCLIB_GSTD_CORE_SOURCES
    "${_SRC}/GcLib/gstd/CpuInformation.cpp"
    "${_SRC}/GcLib/gstd/File.cpp"
    "${_SRC}/GcLib/gstd/GstdUtility.cpp"
    "${_SRC}/GcLib/gstd/Logger.cpp"
)

# gstd subset used by FileArchiver (no scripting VM, no fps controller)
set(GCLIB_GSTD_ARCHIVER_SOURCES
    "${_SRC}/GcLib/gstd/CpuInformation.cpp"
    "${_SRC}/GcLib/gstd/File.cpp"
    "${_SRC}/GcLib/gstd/GstdUtility.cpp"
    "${_SRC}/GcLib/gstd/Logger.cpp"
)

# ---------------------------------------------------------------------------
# directx — D3D9 rendering, input, sound  (replaced in Phase 3/4)
# ---------------------------------------------------------------------------
set(GCLIB_DIRECTX_SOURCES
    "${_SRC}/GcLib/directx/DirectGraphics.cpp"
    "${_SRC}/GcLib/directx/DirectGraphicsBase.cpp"
    "${_SRC}/GcLib/directx/DirectSound.cpp"
    "${_SRC}/GcLib/directx/DxCamera.cpp"
    "${_SRC}/GcLib/directx/DxObject.cpp"
    "${_SRC}/GcLib/directx/DxScript.cpp"
    "${_SRC}/GcLib/directx/DxScriptObjClone.cpp"
    "${_SRC}/GcLib/directx/DxText.cpp"
    "${_SRC}/GcLib/directx/DxUtility.cpp"
    "${_SRC}/GcLib/directx/DxUtilityIntersection.cpp"
    "${_SRC}/GcLib/directx/DxWindow.cpp"
    "${_SRC}/GcLib/directx/HLSL.cpp"
    "${_SRC}/GcLib/directx/MetasequoiaMesh.cpp"
    "${_SRC}/GcLib/directx/RenderObject.cpp"
    "${_SRC}/GcLib/directx/ScriptManager.cpp"
    "${_SRC}/GcLib/directx/Shader.cpp"
    "${_SRC}/GcLib/directx/SystemPanel.cpp"
    "${_SRC}/GcLib/directx/Texture.cpp"
    "${_SRC}/GcLib/directx/TransitionEffect.cpp"
    "${_SRC}/GcLib/directx/VertexBuffer.cpp"
)

# directx subset used by DnhConfig (no full D3D9 pipeline)
set(GCLIB_DIRECTX_CORE_SOURCES
    "${_SRC}/GcLib/directx/DirectGraphicsBase.cpp"
)

# ---------------------------------------------------------------------------
# system — SDL3 window and input (Phase 3+)
# ---------------------------------------------------------------------------
set(GCLIB_SYSTEM_SOURCES
    "${_SRC}/GcLib/system/SDLInput.cpp"
)

# directx subset used by FileArchiver
set(GCLIB_DIRECTX_ARCHIVER_SOURCES
    "${_SRC}/GcLib/directx/DirectGraphicsBase.cpp"
    "${_SRC}/GcLib/directx/DxUtility.cpp"
)

unset(_SRC)
