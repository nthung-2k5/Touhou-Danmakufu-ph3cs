#pragma once

#include "Graphics/RenderState.hpp"
#include "Geometry/Intersect.hpp"
#include "Objects/LegacyD3D.hpp"
#include "Geometry/Shapes.hpp"

namespace danmakufu::script {
//*******************************************************************
// ColorMath
//*******************************************************************
// Small shared helpers for the D3D9-shaped script-facing types (D3DCOLOR, the old LTRB DxRect
// callers now ported to irect/rect) that don't have a natural home elsewhere. The old
// ConstructRotationMatrix/MatrixApplyScaling/RotatePosFromXYZFactor/TransformVertex2D methods
// here were dead code (zero callers) built on the deleted Vectorize:: SIMD helpers and the old
// baked-VERTEX_TLX rendering path - removed rather than ported.
class ColorMath {
public:
  static u8color4 ARGBToColor(D3DCOLOR c);
  static D3DCOLOR ColorToARGB(u8color4 c);

  // D3DCOLOR (0xAARRGGBB) -> out[] = {A, R, G, B}
  static void ToByteArray(D3DCOLOR color, byte *out) {
    out[0] = static_cast<byte>(color >> 24);
    out[1] = static_cast<byte>(color >> 16);
    out[2] = static_cast<byte>(color >> 8);
    out[3] = static_cast<byte>(color);
  }

  // Clamps to [0, 255] and truncates - mirrors the old ColorAccess::ClampColorRet(float) -> byte.
  static byte ClampColorByte(float v);

  // Per-channel modulation of two ARGB colors (mirrors the old ColorAccess::MultiplyColor).
  static D3DCOLOR MultiplyColor(D3DCOLOR a, D3DCOLOR b);

  // The stg-frame + shot/item/enemy "auto-delete when this far outside the frame" clip rect,
  // rebuilt identically at every stage::ShotObject/stage::ItemObject/stage::EnemyObject::_DeleteInAutoClip
  // call site in the old code: irect::fromLTRB(clipBase.left(), clipBase.top(),
  // stgFrame.width()+clipBase.right(), stgFrame.height()+clipBase.bottom()).
  static irect ComputeAutoDeleteClip(const irect &stgFrame, const irect &clipBase);

  static TextureFilter ToTextureFilter(D3DTEXTUREFILTERTYPE f);
};
} // namespace danmakufu::script