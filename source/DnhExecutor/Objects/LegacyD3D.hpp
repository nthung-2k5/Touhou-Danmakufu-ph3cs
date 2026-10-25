#pragma once

// The D3D9-shaped vocabulary the script-facing API still speaks (colors, culling mode, texture
// filter, primitive type). Only the *types and constants* survive - d3d9.h itself is no longer
// included anywhere. The numeric values are D3D9's own, because they are exported to scripts as
// constants (CULL_*, FILTER_*, PRIMITIVE_* in DxScript.cpp) and clamped against in StgStageScript.cpp.
// Objects/DxObject.cpp converts them to the engine's CullMode/TextureFilter/PrimitiveType.

// NOLINTBEGIN(readability-identifier-naming, performance-enum-size)
using D3DCOLOR = uint32_t;

constexpr D3DCOLOR D3DCOLOR_ARGB(const uint32_t a, const uint32_t r, const uint32_t g, const uint32_t b) {
  return (a & 0xff) << 24 | (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff);
}

constexpr D3DCOLOR D3DCOLOR_XRGB(const uint32_t r, const uint32_t g, const uint32_t b) {
  return D3DCOLOR_ARGB(0xff, r, g, b);
}

enum D3DCULL : int {
  D3DCULL_NONE = 1,
  D3DCULL_CW = 2,
  D3DCULL_CCW = 3,
};

enum D3DTEXTUREFILTERTYPE : int {
  D3DTEXF_NONE = 0,
  D3DTEXF_POINT = 1,
  D3DTEXF_LINEAR = 2,
  D3DTEXF_ANISOTROPIC = 3,
};

enum D3DPRIMITIVETYPE : int {
  D3DPT_POINTLIST = 1,
  D3DPT_LINELIST = 2,
  D3DPT_LINESTRIP = 3,
  D3DPT_TRIANGLELIST = 4,
  D3DPT_TRIANGLESTRIP = 5,
  D3DPT_TRIANGLEFAN = 6,
};
// NOLINTEND(readability-identifier-naming, performance-enum-size)
