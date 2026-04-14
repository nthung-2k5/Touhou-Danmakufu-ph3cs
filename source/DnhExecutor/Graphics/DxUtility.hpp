#pragma once

namespace danmakufu {
//*******************************************************************
// DxMath
//*******************************************************************
class DxMath {
public:

  static void ConstructRotationMatrix(D3DXMATRIX *mat, const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY,
                                      const D3DXVECTOR2 &angleZ);
  static void MatrixApplyScaling(D3DXMATRIX *mat, const D3DXVECTOR3 &scale);
  static D3DXVECTOR4 RotatePosFromXYZFactor(D3DXVECTOR4 &vec, D3DXVECTOR2 *angX, D3DXVECTOR2 *angY, D3DXVECTOR2 *angZ);
  static void TransformVertex2D(VERTEX_TLX (&vert)[4], D3DXVECTOR2 *scale, D3DXVECTOR2 *angle, D3DXVECTOR2 *position,
                                D3DXVECTOR2 *textureSize);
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