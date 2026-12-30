
#include "Geometry/DxIntersect.hpp"

#include <cfloat>
#include <cmath>
#include <limits>
#include <numbers>

using namespace danmakufu;

//*******************************************************************
// DxIntersect
//*******************************************************************
Vec<DxPoint> DxIntersect::_Polygon_From_LineW(const DxWidthLine *line) {
  Vec<DxPoint> verts;
  if (std::abs(line->GetWidth()) <= 1.0f) {
    verts.resize(2);
    verts[0] = DxPoint(line->GetX1(), line->GetY1());
    verts[1] = DxPoint(line->GetX2(), line->GetY2());
  } else {
    DxLine splitLine[2];
    if (SplitWidthLine(splitLine, line) != 2U) return verts; // no length

    verts.resize(4);
    verts[0] = DxPoint(splitLine[0].GetX1(), splitLine[0].GetY1());
    verts[1] = DxPoint(splitLine[0].GetX2(), splitLine[0].GetY2());
    verts[2] = DxPoint(splitLine[1].GetX2(), splitLine[1].GetY2());
    verts[3] = DxPoint(splitLine[1].GetX1(), splitLine[1].GetY1());
  }
  return verts;
}

size_t DxIntersect::SplitWidthLine(DxLine *dest, const DxWidthLine *pSrcLine, float mulWidth, bool bForceDouble) {
  float dx = pSrcLine->GetX2() - pSrcLine->GetX1();
  float dy = pSrcLine->GetY2() - pSrcLine->GetY1();

  float dl = hypotf(dx, dy);
  if (dl == 0.0f) return 0U;

  float width = pSrcLine->GetWidth() * mulWidth;

  if (std::abs(width) <= 1.0f) {
    if (!bForceDouble) {
      dest[0] = *(dynamic_cast<const DxLine *>(pSrcLine));
      return 1U;
    } else
      width = 1.0f;
  }

  const float k = width / dl * 0.5f;
  const float ox = dy * k, oy = -dx * k;
  const float x1 = pSrcLine->GetX1(), y1 = pSrcLine->GetY1(), x2 = pSrcLine->GetX2(), y2 = pSrcLine->GetY2();
  dest[0] = DxLine(x1 + ox, y1 + oy, x2 + ox, y2 + oy);
  dest[1] = DxLine(x1 - ox, y1 - oy, x2 - ox, y2 - oy);

  return 2U;
};

//---------------------------------------------------------------------------------------------------------

bool DxIntersect::Point_Polygon(const DxPoint *pos, const Vec<DxPoint> *verts) {
  if (verts->size() < 2) return false;

  // https://wrf.ecse.rpi.edu/Research/Short_Notes/pnpoly.html

  float px = pos->GetX();
  float py = pos->GetY();
  size_t nVert = verts->size();

  {
    float minX = FLT_MAX;
    float maxX = std::numeric_limits<float>::lowest();
    float minY = FLT_MAX;
    float maxY = std::numeric_limits<float>::lowest();
    for (size_t i = 0; i < nVert; ++i) {
      minX = std::min(minX, (*verts)[i].GetX());
      maxX = std::max(maxX, (*verts)[i].GetX());
      minY = std::min(minY, (*verts)[i].GetY());
      maxY = std::max(maxY, (*verts)[i].GetY());
    }

    // First, check against the bounding box
    if (px < minX || px > maxX || py < minY || py > maxY) return false;
  }

  // Fire up the raycasting :(
  bool bInside = false;
  for (size_t i = 0; i < nVert; ++i) {
    size_t j = (i + 1) % nVert;

    float p1x = (*verts)[i].GetX();
    float p1y = (*verts)[i].GetY();
    float p2x = (*verts)[j].GetX();
    float p2y = (*verts)[j].GetY();

    if ((p1y > py) != (p2y > py)) {
      if (px < ((p2x - p1x) * (py - p1y) / (p2y - p1y) + p1x)) bInside = !bInside;
    }
  }
  return bInside;
}

bool DxIntersect::Point_Circle(const DxPoint *pos, const DxCircle *circle) {
  float dx = pos->GetX() - circle->GetX();
  float dy = pos->GetY() - circle->GetY();
  return Math::HypotSq(dx, dy) <= (circle->GetR() * circle->GetR());
}

bool DxIntersect::Point_Ellipse(const DxPoint *pos, const DxEllipse *ellipse) {
  float dx = pos->GetX() - ellipse->GetX();
  float dy = pos->GetY() - ellipse->GetY();
  float ea2 = ellipse->GetA() * ellipse->GetA();
  float eb2 = ellipse->GetB() * ellipse->GetB();
  return ((dx * dx) / ea2 + (dy * dy) / eb2) <= 1;
}

bool DxIntersect::Point_Line(const DxPoint *pos, const DxLine *line) {
  constexpr const float MARGIN = 2.0f;

  float dx = line->GetX2() - line->GetX1();
  float dy = line->GetY2() - line->GetY1();
  float dcx = pos->GetX() - line->GetX1();
  float dcy = pos->GetY() - line->GetY1();

  float dd = hypot(dx, dy);
  float i_dd = 1.0f / dd;
  float dp_1 = (dx * dcy - dy * dcx) * i_dd;
  float dp_2 = (dx * dcx + dy * dcy) * i_dd;

  return (dp_2 >= 0) && (dp_2 <= dd) && (std::abs(dp_1) <= MARGIN);
}

bool DxIntersect::Point_LineW(const DxPoint *pos, const DxWidthLine *line) {
  if (std::abs(line->GetWidth()) <= 1.0f) {
    return Point_Line(pos, dynamic_cast<const DxLine *>(line));
  }
  Vec<DxPoint> verts = _Polygon_From_LineW(line);
  return Point_Polygon(pos, &verts);
}

bool DxIntersect::Point_RegularPolygon(const DxPoint *pos, const DxRegularPolygon *polygon) {
  Math::DVec2 cpos{pos->GetX(), pos->GetY()};
  if (polygon->GetAngle() != 0.0f) {
    {
      // rotate about the polygon center
      const double a = -polygon->GetAngle(), cx = polygon->GetX(), cy = polygon->GetY();
      const double sn = std::sin(a), cs = std::cos(a);
      const double dx = cpos[0] - cx, dy = cpos[1] - cy;
      cpos[0] = cx + dx * cs - dy * sn;
      cpos[1] = cy + dx * sn + dy * cs;
    }
  }

  float f = static_cast<float>(std::numbers::pi / polygon->GetSide());
  float cf = cosf(f);
  float dx = static_cast<float>(cpos[0] - polygon->GetX());
  float dy = static_cast<float>(cpos[1] - polygon->GetY());
  float dist = hypotf(dy, dx);

  bool res = dist <= polygon->GetR();
  if (res) {
    double r_apothem = polygon->GetR() * cf;
    res = dist <= r_apothem;
    if (!res) {
      double ang = fmod(Math::NormalizeAngleRad(atan2(dy, dx)), 2 * f);
      res = dist <= (r_apothem / cos(ang - f));
    }
  }
  return res;
}

//---------------------------------------------------------------------------------------------------------
// Rounded boxes: two touch when their boxes come within the sum of their radii
//---------------------------------------------------------------------------------------------------------
namespace {
// The squared distance from a point to a box without its radius; 0 inside it
float coreDistanceSq(const vec2 &point, const DxRoundedBox &box) {
  const vec2 offset = point - box.GetCenter();
  const vec2 local{glm::dot(offset, box.GetAxis()), glm::dot(offset, box.GetCrossAxis())};
  const vec2 outside = glm::max(glm::abs(local) - box.GetHalf(), 0.f);
  return glm::dot(outside, outside);
}

// Half the width of a box (without its radius) as seen along a unit direction
float coreExtent(const DxRoundedBox &box, const vec2 &direction) {
  return box.GetHalf().x * std::abs(glm::dot(box.GetAxis(), direction)) +
         box.GetHalf().y * std::abs(glm::dot(box.GetCrossAxis(), direction));
}

// Separating axis test on the two boxes without their radii; a box with no height or width is a segment or a point
bool coresOverlap(const DxRoundedBox &a, const DxRoundedBox &b) {
  const vec2 between = b.GetCenter() - a.GetCenter();
  for (const vec2 &axis : {a.GetAxis(), a.GetCrossAxis(), b.GetAxis(), b.GetCrossAxis()}) {
    if (std::abs(glm::dot(between, axis)) > coreExtent(a, axis) + coreExtent(b, axis)) return false;
  }
  return true;
}

bool cornerWithin(const DxRoundedBox &corners, const DxRoundedBox &box, const float reachSq) {
  const vec2 along = corners.GetAxis() * corners.GetHalf().x, across = corners.GetCrossAxis() * corners.GetHalf().y;
  for (const vec2 &corner : {along + across, along - across, across - along, -along - across}) {
    if (coreDistanceSq(corners.GetCenter() + corner, box) <= reachSq) return true;
  }
  return false;
}
} // namespace

bool DxIntersect::Circle_Box(const DxCircle *circle, const DxRoundedBox *box) {
  const float reach = circle->GetR() + box->GetRadius();
  return coreDistanceSq(vec2{circle->GetX(), circle->GetY()}, *box) <= reach * reach;
}

bool DxIntersect::Box_Box(const DxRoundedBox *box1, const DxRoundedBox *box2) {
  if (coresOverlap(*box1, *box2)) return true;
  // Apart: the closest points of two convex shapes that do not overlap include a corner of one of them
  const float reach = box1->GetRadius() + box2->GetRadius();
  return cornerWithin(*box1, *box2, reach * reach) || cornerWithin(*box2, *box1, reach * reach);
}

bool DxIntersect::Box_LineW(const DxRoundedBox *box, const DxWidthLine *line) {
  const float width = std::abs(line->GetWidth());
  DxRoundedBox other = DxRoundedBox::Capsule(line->GetX1(), line->GetY1(), line->GetX2(), line->GetY2(), 0.f);
  if (width > 1.0f) {
    if (other.GetHalf().x == 0.f) return false; // a wide line with no length covers nothing
    other = DxRoundedBox(other.GetCenter(), other.GetAxis(), vec2{other.GetHalf().x, width * 0.5f}, 0.f);
  }
  return Box_Box(box, &other);
}

bool DxIntersect::Circle_Polygon(const DxCircle *circle, const Vec<DxPoint> *verts) {
  return Polygon_Circle(verts, circle);
}

bool DxIntersect::Circle_Circle(const DxCircle *circle1, const DxCircle *circle2) {
  float dd = Math::HypotSq(circle1->GetX() - circle2->GetX(), circle1->GetY() - circle2->GetY());
  float rr = circle1->GetR() + circle2->GetR();
  return dd <= (rr * rr);
}

bool DxIntersect::Circle_Ellipse(const DxCircle *circle, const DxEllipse *ellipse) {
  float cx = circle->GetX();
  float cy = circle->GetY();
  float cr = circle->GetR();
  float ex = ellipse->GetX();
  float ey = ellipse->GetY();
  float ea = ellipse->GetA();
  float eb = ellipse->GetB();

  float dx = ex - cx;
  float dy = ey - cy;
  float dx2 = dx * dx;
  float dy2 = dy * dy;

  float cr2 = cr * cr;
  float i_ea2 = 1.0f / (ea * ea);
  float i_eb2 = 1.0f / (eb * eb);

  // One's origin is inside the other
  if (((dx2 + dy2) <= cr2) || ((dx2 * i_ea2 + dy2 * i_eb2) <= 1)) return true;

  float dd = sqrtf(dx2 + dy2);

  // Eccentricity is negligible, just use a circle-circle intersection
  if (std::abs(ea - eb) < 0.1) return dd <= (cr + ea);

  float th_c = dx / dd;
  float th_s = dy / dd;

  // Point on the ellipse
  float p1_x = ex - ea * th_c;
  float p1_y = ey - eb * th_s;
  if (Math::HypotSq(p1_x - cx, p1_y - cy) <= cr2) return true;

  // Point on the circle
  float p2_x = cx + cr * th_c;
  float p2_y = cy + cr * th_s;
  float dx_p2e = p2_x - ex;
  float dy_p2e = p2_y - ey;
  if (((dx_p2e * dx_p2e) * i_ea2 + (dy_p2e * dy_p2e) * i_eb2) <= 1) return true;

  return false;
}

bool DxIntersect::Circle_Line(const DxCircle *circle, const DxLine *line) {
  float dx = line->GetX2() - line->GetX1();
  float dy = line->GetY2() - line->GetY1();
  float dcx = circle->GetX() - line->GetX1();
  float dcy = circle->GetY() - line->GetY1();

  float dp1 = dx * dx + dy * dy;
  float dp2 = dx * dcx + dy * dcy;
  float t = dp1 > 0 ? std::clamp<float>(dp2 / dp1, 0, 1) : 0.0f; // a segment with no length is a point

  float hx = line->GetX1() + dx * t;
  float hy = line->GetY1() + dy * t;
  float hd = Math::HypotSq(hx - circle->GetX(), hy - circle->GetY());
  return hd <= (circle->GetR() * circle->GetR());
}

bool DxIntersect::Circle_LineW(const DxCircle *circle, const DxWidthLine *line) {
  /*
          A----B	(x1, y1)
          |    |
          |    |
          D----C	(x2, y2)

          <---->	width
  */
  float cx = circle->GetX();
  float cy = circle->GetY();
  float cr = circle->GetR();
  float x1 = line->GetX1();
  float y1 = line->GetY1();
  float x2 = line->GetX2();
  float y2 = line->GetY2();
  float lw = line->GetWidth();

  float rr = cr * cr;
  float cen_x = (x1 + x2) / 2.0f;
  float cen_y = (y1 + y2) / 2.0f;
  float dx = x2 - x1;
  float dy = y2 - y1;
  float line_hh = Math::HypotSq(dx, dy);
  if (line_hh == 0.0f) return false; // no length: no direction to be wide across, so it covers nothing
  float line_h = sqrtf(line_hh);

  float rcos = dx / line_h;
  float rsin = dy / line_h;

  float cross_x = std::abs(rcos * (cen_y - cy) - rsin * (cen_x - cx)) * 2.0f;
  float cross_y = std::abs(rsin * (cen_y - cy) + rcos * (cen_x - cx)) * 2.0f;

  bool intersect_w = cross_x <= lw;
  bool intersect_h = cross_y <= line_h;
  if (intersect_w && intersect_h) // The circle's center lies inside the rectangle
    return true;
  else if (intersect_w || intersect_h) {
    // The circle's center lies within these regions
    /*
                    |here|
            ----A----B----
            here|    |here
            ----D----C----
                    |here|
    */

    float r2 = cr * 2.0f;
    if (intersect_w && (cross_y <= line_h + r2)) // Horizontal regions
      return true;
    if (intersect_h && (cross_x <= lw + r2)) // Vertical regions
      return true;
    return false;
  }

  float l_uw = lw / line_h * 0.5f;
  float nx = dx * l_uw;
  float ny = dy * l_uw;

  // The circle's center lies within the outer diagonal regions
  /*
          here|    |here
          ----A----B----
                  |    |
          ----D----C----
          here|    |here
  */

#define CHK_DIST(tx, ty) (Math::HypotSq((tx) - cx, (ty) - cy) <= rr)
  if (CHK_DIST(x1 - ny, y1 + nx) || CHK_DIST(x1 + ny, y1 - nx) || CHK_DIST(x2 + ny, y2 - nx) ||
      CHK_DIST(x2 - ny, y2 + nx))
    return true;
#undef CHK_DIST

  return false;
}

bool DxIntersect::Circle_RegularPolygon(const DxCircle *circle, const DxRegularPolygon *polygon) {
  float cx = circle->GetX();
  float cy = circle->GetY();
  float cr = circle->GetR();

  if (cr > 1.0f) {
    float px = polygon->GetX();
    float py = polygon->GetY();
    float pr = polygon->GetR();
    size_t ps = polygon->GetSide();
    float pa = polygon->GetAngle();

    float f = static_cast<float>((2.0 * std::numbers::pi) / ps);
    for (size_t i = 0; i < ps; i++, pa += f) {
      float d_pe_cx = (px + pr * cosf(pa)) - cx;
      float d_pe_cy = (py + pr * sinf(pa)) - cy;

      // Check if any of the polygon's vertices are inside the circle
      float dist_ec = hypot(d_pe_cx, d_pe_cy);
      if (dist_ec <= cr) return true;

      float theta_c = d_pe_cx / dist_ec;
      float theta_s = d_pe_cy / dist_ec;

      // Check if the point is inside the polygon
      DxPoint tmpPoint(cx + cr * theta_c, cy + cr * theta_s);
      if (Point_RegularPolygon(&tmpPoint, polygon)) return true;
    }
    return false;
  } else {
    return Point_RegularPolygon(dynamic_cast<const DxPoint *>(circle), polygon);
  }
}

bool DxIntersect::Line_Polygon(const DxLine *line, const Vec<DxPoint> *verts) { return Polygon_Line(verts, line); }

bool DxIntersect::Line_Circle(const DxLine *line, const DxCircle *circle) { return Circle_Line(circle, line); }

bool DxIntersect::Line_Ellipse(const DxLine *line, const DxEllipse *ellipse) {
  float ex = ellipse->GetX();
  float ey = ellipse->GetY();
  float ea = ellipse->GetA();
  float eb = ellipse->GetB();
  float x1 = line->GetX1() - ex;
  float y1 = line->GetY1() - ey;
  float x2 = line->GetX2() - ex;
  float y2 = line->GetY2() - ey;

  float dlx = x2 - x1;
  float dly = y2 - y1;
  float i_ea2 = 1.0f / (ea * ea);
  float i_eb2 = 1.0f / (eb * eb);

  float A = (dlx * dlx) * i_ea2 + (dly * dly) * i_eb2;
  float B = (2 * x1 * dlx) * i_ea2 + (2 * y1 * dly) * i_eb2;
  float C = (x1 * x1) * i_ea2 + (y1 * y1) * i_eb2 - 1.0f;

  float det = B * B - 4.0f * A * C;
  if (det == 0) {
    float t = -B / (2.0f * A);
    return t >= 0 && t <= 1;
  } else if (det > 0) {
    float detsq = sqrtf(det);
    float i_2a = 1.0f / (2.0f * A);
    float t1 = (-B + detsq) * i_2a;
    float t2 = (-B - detsq) * i_2a;
    return (t1 >= 0 && t1 <= 1) || (t2 >= 0 && t2 <= 1);
  }
  return false;
}

bool DxIntersect::Line_Line(const DxLine *line1, const DxLine *line2) {
  float dx1 = line1->GetX2() - line1->GetX1(), dy1 = line1->GetY2() - line1->GetY1();
  float dx2 = line2->GetX2() - line2->GetX1(), dy2 = line2->GetY2() - line2->GetY1();

  // Doubles hold the products of two floats exactly
  const double ox = static_cast<double>(line2->GetX1()) - line1->GetX1();
  const double oy = static_cast<double>(line2->GetY1()) - line1->GetY1();
  const double det = static_cast<double>(dx1) * dy2 - static_cast<double>(dx2) * dy1;
  // How far along line2 (s) and line1 (t) the two infinite lines cross, both still multiplied by det
  const double s = dx1 * -oy - dy1 * -ox;
  const double t = dx2 * -oy - dy2 * -ox;

  if (det == 0) {
    // Parallel, or at least one is a single point: they touch only if they lie on one line and their spans overlap.
    // Each direction is tested, since a point has none and would pass as being on any line.
    if (s != 0 || t != 0) return false;

    const auto spansOverlap = [](const float a1, const float a2, const float b1, const float b2) {
      return std::max(std::min(a1, a2), std::min(b1, b2)) <= std::min(std::max(a1, a2), std::max(b1, b2));
    };
    return spansOverlap(line1->GetX1(), line1->GetX2(), line2->GetX1(), line2->GetX2()) &&
           spansOverlap(line1->GetY1(), line1->GetY2(), line2->GetY1(), line2->GetY2());
  }

  // Both fractions within [0, 1], compared without dividing: a rounded 1 / det would lose segments that meet at an end
  const auto within = [det](const double v) { return det > 0 ? v >= 0 && v <= det : v <= 0 && v >= det; };
  return within(s) && within(t);
}

bool DxIntersect::Line_LineW(const DxLine *line1, const DxWidthLine *line2) {
  Vec<DxPoint> verts2 = _Polygon_From_LineW(line2);
  return Polygon_Line(&verts2, line1);
}

bool DxIntersect::Line_RegularPolygon(const DxLine *line, const DxRegularPolygon *polygon) {
  float pr = polygon->GetR();
  size_t ps = polygon->GetSide();
  float pa = polygon->GetAngle();

  Vec<DxPoint> tmpVerts;
  tmpVerts.resize(ps);

  float f = static_cast<float>((2.0 * std::numbers::pi) / ps);
  for (size_t i = 0; i < ps; i++, pa += f) {
    float p_sx = polygon->GetX() + pr * cosf(pa);
    float p_sy = polygon->GetY() + pr * sinf(pa);
    tmpVerts[i] = DxPoint(p_sx, p_sy);
  }

  return Line_Polygon(line, &tmpVerts);
}

bool DxIntersect::LineW_Polygon(const DxWidthLine *line, const Vec<DxPoint> *verts) {
  Vec<DxPoint> verts2 = _Polygon_From_LineW(line);
  return Polygon_Polygon(&verts2, verts);
}

bool DxIntersect::LineW_Circle(const DxWidthLine *line, const DxCircle *circle) {
  Vec<DxPoint> verts = _Polygon_From_LineW(line);
  return Polygon_Circle(&verts, circle);
}

bool DxIntersect::LineW_Ellipse(const DxWidthLine *line, const DxEllipse *ellipse) {
  Vec<DxPoint> verts = _Polygon_From_LineW(line);
  return Polygon_Ellipse(&verts, ellipse);
}

bool DxIntersect::LineW_Line(const DxWidthLine *line1, const DxLine *line2) {
  Vec<DxPoint> verts = _Polygon_From_LineW(line1);
  return Polygon_Line(&verts, line2);
}

bool DxIntersect::LineW_LineW(const DxWidthLine *line1, const DxWidthLine *line2) {
  float wd1 = line1->GetWidth();
  float wd2 = line2->GetWidth();
  bool bValid1 = std::abs(wd1) > 1.0f;
  bool bValid2 = std::abs(wd2) > 1.0f;
  if (bValid1 && bValid2) {
    Vec<DxPoint> verts1 = _Polygon_From_LineW(line1);
    Vec<DxPoint> verts2 = _Polygon_From_LineW(line2);
    return Polygon_Polygon(&verts1, &verts2);
  } else if (bValid1) { // line2 is a simple DxLine
    return LineW_Line(line1, dynamic_cast<const DxLine *>(line2));
  } else if (bValid2) { // line1 is a simple DxLine
    return LineW_Line(line2, dynamic_cast<const DxLine *>(line1));
  } else { // Both are simple DxLines
    return Line_Line(dynamic_cast<const DxLine *>(line1), dynamic_cast<const DxLine *>(line2));
  }
  return false;
}

bool DxIntersect::LineW_RegularPolygon(const DxWidthLine *line, const DxRegularPolygon *polygon) {
  Vec<DxPoint> verts = _Polygon_From_LineW(line);
  return Polygon_RegularPolygon(&verts, polygon);
}

bool DxIntersect::Polygon_Polygon(const Vec<DxPoint> *verts1, const Vec<DxPoint> *verts2) {
  size_t vertCount1 = verts1->size();
  size_t vertCount2 = verts2->size();
  if (vertCount1 < 2 || vertCount2 < 2) return false;

  const Vec<DxPoint> *listPolygon[2] = {verts1, verts2};
  for (size_t iPoly = 0U; iPoly < 2; ++iPoly) {
    const Vec<DxPoint> *pPolygon = listPolygon[iPoly];
    size_t countVert = pPolygon->size();

    for (size_t iPoint = 0U; iPoint < countVert; ++iPoint) {
      const DxPoint *p1 = &pPolygon->at(iPoint);
      const DxPoint *p2 = &pPolygon->at((iPoint + 1) % countVert);

      float dx = p1->GetX() - p2->GetX();
      float dy = p2->GetY() - p1->GetY();

      float minA = FLT_MAX, maxA = std::numeric_limits<float>::lowest();
      float minB = FLT_MAX, maxB = std::numeric_limits<float>::lowest();
      for (size_t iPA = 0U; iPA < vertCount1; ++iPA) {
        float proj = dy * verts1->at(iPA).GetX() + dx * verts1->at(iPA).GetY();
        minA = std::min(minA, proj);
        maxA = std::max(maxA, proj);
      }
      for (size_t iPB = 0U; iPB < vertCount2; ++iPB) {
        float proj = dy * verts2->at(iPB).GetX() + dx * verts2->at(iPB).GetY();
        minB = std::min(minB, proj);
        maxB = std::max(maxB, proj);
      }

      if (maxA < minB || maxB < minA) return false;
    }
  }
  return true;
}

bool DxIntersect::Polygon_Circle(const Vec<DxPoint> *verts, const DxCircle *circle) {
  if (verts->size() < 2) return false;

  // Check if circle center is inside the polygon
  if (Point_Polygon(dynamic_cast<const DxPoint *>(circle), verts)) return true;

  for (size_t i = 0; i < verts->size(); ++i) {
    size_t j = (i + 1) % verts->size();

    DxLine tmpLine((*verts)[i].GetX(), (*verts)[i].GetY(), (*verts)[j].GetX(), (*verts)[j].GetY());
    if (Line_Circle(&tmpLine, circle)) return true;
  }
  return false;
}

bool DxIntersect::Polygon_Ellipse(const Vec<DxPoint> *verts, const DxEllipse *ellipse) {
  if (verts->size() < 2) return false;

  // Check if ellipse center is inside the polygon
  if (Point_Polygon(dynamic_cast<const DxPoint *>(ellipse), verts)) return true;

  for (size_t i = 0; i < verts->size(); ++i) {
    size_t j = (i + 1) % verts->size();

    DxLine tmpLine((*verts)[i].GetX(), (*verts)[i].GetY(), (*verts)[j].GetX(), (*verts)[j].GetY());
    if (Line_Ellipse(&tmpLine, ellipse)) return true;
  }
  return false;
}

bool DxIntersect::Polygon_Line(const Vec<DxPoint> *verts, const DxLine *line) {
  if (verts->size() < 2) return false;

  // Check if either of the line terminals are inside the polygon
  DxPoint tmpPoint = DxPoint(line->GetX1(), line->GetY1());
  if (Point_Polygon(&tmpPoint, verts)) return true;
  tmpPoint = DxPoint(line->GetX2(), line->GetY2());
  if (Point_Polygon(&tmpPoint, verts)) return true;

  for (size_t i = 0; i < verts->size(); ++i) {
    size_t j = (i + 1) % verts->size();

    DxLine tmpLine((*verts)[i].GetX(), (*verts)[i].GetY(), (*verts)[j].GetX(), (*verts)[j].GetY());
    if (Line_Line(line, &tmpLine)) return true;
  }
  return false;
}

bool DxIntersect::Polygon_LineW(const Vec<DxPoint> *verts, const DxWidthLine *line) {
  Vec<DxPoint> verts2 = _Polygon_From_LineW(line);
  return Polygon_Polygon(&verts2, verts);
}

bool DxIntersect::Polygon_RegularPolygon(const Vec<DxPoint> *verts, const DxRegularPolygon *polygon) {
  float pr = polygon->GetR();
  size_t ps = polygon->GetSide();
  float pa = polygon->GetAngle();

  Vec<DxPoint> tmpVerts;
  tmpVerts.resize(ps);

  float f = static_cast<float>((2.0 * std::numbers::pi) / ps);
  for (size_t i = 0; i < ps; i++, pa += f) {
    float p_sx = polygon->GetX() + pr * cosf(pa);
    float p_sy = polygon->GetY() + pr * sinf(pa);
    tmpVerts[i] = DxPoint(p_sx, p_sy);
  }

  return Polygon_Polygon(verts, &tmpVerts);
}
