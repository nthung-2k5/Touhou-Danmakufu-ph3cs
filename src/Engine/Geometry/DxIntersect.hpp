#pragma once

#include "Geometry/Shapes.hpp"

namespace danmakufu {
//*******************************************************************
// DxIntersect
//	Overlap tests between the shapes of Shapes.hpp. Pure geometry with no graphics dependency, so the unit tests build it
//	on its own. @std/geometry (game/script/stdlib/geometry.lua) offers the same family of tests to scripts.
//*******************************************************************
class DxIntersect {
public:
  static inline DxWidthLine _LineW_From_Line(const DxLine *line) {
    return DxWidthLine(line->GetX1(), line->GetY1(), line->GetX2(), line->GetY2(), 1.0f);
  }

  // The corners of a line wider than 1; the two ends of a thinner one; nothing for a wide line with no length (it has no
  // direction to be wide across, so it covers nothing).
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

  // Rounded boxes (rectangles and capsules). None of these allocates.
  static bool Circle_Box(const DxCircle *circle, const DxRoundedBox *box);
  static bool Box_Box(const DxRoundedBox *box1, const DxRoundedBox *box2);
  // The line counts as it does in LineW_LineW: a flat-ended rectangle when wider than 1 (nothing if it has no length), else a segment
  static bool Box_LineW(const DxRoundedBox *box, const DxWidthLine *line);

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
