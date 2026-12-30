#pragma once

#include "danmakufu/geometry/Shapes.hpp"

namespace danmakufu::geometry {
//*******************************************************************
// Intersect
//	Overlap tests between the shapes of Shapes.hpp. Pure geometry with no graphics dependency, so the unit tests build it
//	on its own. @std/math/geometry (data/game/script/stdlib/math/geometry.lua) offers the same family of tests to scripts.
//*******************************************************************
class Intersect {
public:
  static inline WidthLine _LineW_From_Line(const Line *line) {
    return WidthLine(line->GetX1(), line->GetY1(), line->GetX2(), line->GetY2(), 1.0f);
  }

  // The corners of a line wider than 1; the two ends of a thinner one; nothing for a wide line with no length (it has no
  // direction to be wide across, so it covers nothing).
  static Vec<Point> _Polygon_From_LineW(const WidthLine *line);

  static size_t SplitWidthLine(Line *dest, const WidthLine *src, float mulWidth = 1.0f, bool bForceDouble = false);

  //----------------------------------------------------------------

  static bool Point_Polygon(const Point *pos, const Vec<Point> *verts);
  static bool Point_Circle(const Point *pos, const Circle *circle);
  static bool Point_Ellipse(const Point *pos, const Ellipse *ellipse);
  static bool Point_Line(const Point *pos, const Line *line);
  static bool Point_LineW(const Point *pos, const WidthLine *line);
  static bool Point_RegularPolygon(const Point *pos, const RegularPolygon *polygon);

  static bool Circle_Polygon(const Circle *circle, const Vec<Point> *verts);
  static bool Circle_Circle(const Circle *circle1, const Circle *circle2);
  static bool Circle_Ellipse(const Circle *circle, const Ellipse *ellipse);
  static bool Circle_Line(const Circle *circle, const Line *line);
  static bool Circle_LineW(const Circle *circle, const WidthLine *line);
  static bool Circle_RegularPolygon(const Circle *circle, const RegularPolygon *polygon);

  // Rounded boxes (rectangles and capsules). None of these allocates.
  static bool Circle_Box(const Circle *circle, const RoundedBox *box);
  static bool Box_Box(const RoundedBox *box1, const RoundedBox *box2);
  // The line counts as it does in LineW_LineW: a flat-ended rectangle when wider than 1 (nothing if it has no length), else a segment
  static bool Box_LineW(const RoundedBox *box, const WidthLine *line);

  static bool Line_Polygon(const Line *line, const Vec<Point> *verts);
  static bool Line_Circle(const Line *line, const Circle *circle);
  static bool Line_Ellipse(const Line *line, const Ellipse *ellipse);
  static bool Line_Line(const Line *line1, const Line *line2);
  static bool Line_LineW(const Line *line1, const WidthLine *line2);
  static bool Line_RegularPolygon(const Line *line, const RegularPolygon *polygon);

  static bool LineW_Polygon(const WidthLine *line, const Vec<Point> *verts);
  static bool LineW_Circle(const WidthLine *line, const Circle *circle);
  static bool LineW_Ellipse(const WidthLine *line, const Ellipse *ellipse);
  static bool LineW_Line(const WidthLine *line1, const Line *line2);
  static bool LineW_LineW(const WidthLine *line1, const WidthLine *line2);
  static bool LineW_RegularPolygon(const WidthLine *line, const RegularPolygon *polygon);

  static bool Polygon_Polygon(const Vec<Point> *verts1, const Vec<Point> *verts2);
  static bool Polygon_Circle(const Vec<Point> *verts, const Circle *circle);
  static bool Polygon_Ellipse(const Vec<Point> *verts, const Ellipse *ellipse);
  static bool Polygon_Line(const Vec<Point> *verts, const Line *line);
  static bool Polygon_LineW(const Vec<Point> *verts, const WidthLine *line);
  static bool Polygon_RegularPolygon(const Vec<Point> *verts, const RegularPolygon *polygon);
};
} // namespace danmakufu::geometry
