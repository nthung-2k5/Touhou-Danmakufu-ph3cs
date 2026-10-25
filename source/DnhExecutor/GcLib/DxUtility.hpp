#pragma once

#include "../Graphics/RenderState.hpp"
#include "LegacyD3D.hpp"
#include "Shapes.hpp"

namespace danmakufu {
//*******************************************************************
// DxMath
//*******************************************************************
// Small shared helpers for the D3D9-shaped script-facing types (D3DCOLOR, the old LTRB DxRect
// callers now ported to irect/rect) that don't have a natural home elsewhere. The old
// ConstructRotationMatrix/MatrixApplyScaling/RotatePosFromXYZFactor/TransformVertex2D methods
// here were dead code (zero callers) built on the deleted Vectorize:: SIMD helpers and the old
// baked-VERTEX_TLX rendering path - removed rather than ported.
class DxMath {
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
  // rebuilt identically at every StgShotObject/StgItemObject/StgEnemyObject::_DeleteInAutoClip
  // call site in the old code: irect::fromLTRB(clipBase.left(), clipBase.top(),
  // stgFrame.width()+clipBase.right(), stgFrame.height()+clipBase.bottom()).
  static irect ComputeAutoDeleteClip(const irect &stgFrame, const irect &clipBase);

  static TextureFilter ToTextureFilter(D3DTEXTUREFILTERTYPE f);
};

class DxIntersect {
public:
  static inline DxWidthLine _LineW_From_Line(const DxLine *line) {
    return DxWidthLine(line->GetX1(), line->GetY1(), line->GetX2(), line->GetY2(), 1.0f);
  }

  static Vec<DxPoint> _Polygon_From_LineW(const DxWidthLine *line);

  static size_t SplitWidthLine(DxLine *dest, const DxWidthLine *src, float mulWidth = 1.0f, bool bForceDouble = false);

  //----------------------------------------------------------------

  static bool Point_Polygon(const DxPoint *pos, const Vec<DxPoint> *verts);
  static bool Point_Circle(const DxPoint *pos, const DxCircle *circle);
  static bool Point_Ellipse(const DxPoint *pos, const DxEllipse *ellipse);
  static bool Point_Line(const DxPoint *pos, const DxLine *line);
  static bool Point_LineW(const DxPoint *pos, const DxWidthLine *line);
  static bool Point_RegularPolygon(const DxPoint *pos, const DxRegularPolygon *polygon);

  static bool Circle_Polygon(const DxCircle *circle, const Vec<DxPoint> *verts);
  static bool Circle_Circle(const DxCircle *circle1, const DxCircle *circle2);
  static bool Circle_Ellipse(const DxCircle *circle, const DxEllipse *ellipse);
  static bool Circle_Line(const DxCircle *circle, const DxLine *line);
  static bool Circle_LineW(const DxCircle *circle, const DxWidthLine *line);
  static bool Circle_RegularPolygon(const DxCircle *circle, const DxRegularPolygon *polygon);

  static bool Line_Polygon(const DxLine *line, const Vec<DxPoint> *verts);
  static bool Line_Circle(const DxLine *line, const DxCircle *circle);
  static bool Line_Ellipse(const DxLine *line, const DxEllipse *ellipse);
  static bool Line_Line(const DxLine *line1, const DxLine *line2);
  static bool Line_LineW(const DxLine *line1, const DxWidthLine *line2);
  static bool Line_RegularPolygon(const DxLine *line, const DxRegularPolygon *polygon);

  static bool LineW_Polygon(const DxWidthLine *line, const Vec<DxPoint> *verts);
  static bool LineW_Circle(const DxWidthLine *line, const DxCircle *circle);
  static bool LineW_Ellipse(const DxWidthLine *line, const DxEllipse *ellipse);
  static bool LineW_Line(const DxWidthLine *line1, const DxLine *line2);
  static bool LineW_LineW(const DxWidthLine *line1, const DxWidthLine *line2);
  static bool LineW_RegularPolygon(const DxWidthLine *line, const DxRegularPolygon *polygon);

  static bool Polygon_Polygon(const Vec<DxPoint> *verts1, const Vec<DxPoint> *verts2);
  static bool Polygon_Circle(const Vec<DxPoint> *verts, const DxCircle *circle);
  static bool Polygon_Ellipse(const Vec<DxPoint> *verts, const DxEllipse *ellipse);
  static bool Polygon_Line(const Vec<DxPoint> *verts, const DxLine *line);
  static bool Polygon_LineW(const Vec<DxPoint> *verts, const DxWidthLine *line);
  static bool Polygon_RegularPolygon(const Vec<DxPoint> *verts, const DxRegularPolygon *polygon);
};
} // namespace danmakufu