#include <doctest/doctest.h>

#include "danmakufu/geometry/Intersect.hpp"

#include <algorithm>

using namespace danmakufu;

namespace {
// A laser, as the intersection manager sees it
geometry::WidthLine line(const float x1, const float y1, const float x2, const float y2, const float width) {
  return geometry::WidthLine(x1, y1, x2, y2, width);
}

// Both argument orders: which target comes first depends on the lists the manager happens to build
bool lasersTouch(const geometry::WidthLine &a, const geometry::WidthLine &b) {
  const bool forwards = geometry::Intersect::LineW_LineW(&a, &b);
  CHECK(geometry::Intersect::LineW_LineW(&b, &a) == forwards);
  return forwards;
}

// An exact reference for segments with whole-number ends
struct IPoint {
  long x, y;
};

long orientation(const IPoint a, const IPoint b, const IPoint c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool withinBounds(const IPoint a, const IPoint b, const IPoint p) {
  return std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}

bool segmentsTouch(const IPoint a, const IPoint b, const IPoint c, const IPoint d) {
  const long o1 = orientation(a, b, c), o2 = orientation(a, b, d), o3 = orientation(c, d, a), o4 = orientation(c, d, b);
  if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) return true;
  return (o1 == 0 && withinBounds(a, b, c)) || (o2 == 0 && withinBounds(a, b, d)) || (o3 == 0 && withinBounds(c, d, a)) ||
         (o4 == 0 && withinBounds(c, d, b));
}
} // namespace

TEST_CASE("collision: parallel thin lines touch only on the same line with overlapping spans") {
  CHECK_FALSE(lasersTouch(line(100, 100, 300, 100, 1), line(100, 300, 300, 300, 1)));
  CHECK_FALSE(lasersTouch(line(100, 100, 300, 300, 0), line(110, 100, 310, 300, 0)));
  CHECK(lasersTouch(line(100, 100, 300, 100, 0), line(200, 100, 400, 100, 0)));
  CHECK(lasersTouch(line(100, 100, 300, 100, 0), line(300, 100, 400, 100, 0))); // end to end
  CHECK_FALSE(lasersTouch(line(100, 100, 300, 100, 0), line(301, 100, 400, 100, 0)));
  CHECK(lasersTouch(line(100, 100, 100, 300, 1), line(100, 200, 100, 250, 1))); // one inside the other, upright
  CHECK_FALSE(lasersTouch(line(100, 100, 100, 300, 1), line(100, 310, 100, 350, 1)));
}

TEST_CASE("collision: a thin line parallel to a wide one hits only inside its width") {
  const geometry::WidthLine wide = line(100, 100, 300, 100, 10);
  CHECK_FALSE(lasersTouch(wide, line(100, 300, 300, 300, 1)));
  CHECK_FALSE(lasersTouch(wide, line(100, 106, 300, 106, 1)));
  CHECK(lasersTouch(wide, line(100, 104, 300, 104, 1)));
  CHECK(lasersTouch(wide, line(50, 105, 350, 105, 1))); // along the edge, both ends outside
}

TEST_CASE("collision: thin line segments agree with exact arithmetic on every pair of a small grid") {
  Vec<std::pair<IPoint, IPoint>> segments;
  for (long a = 0; a < 16; ++a)
    for (long b = 0; b < 16; ++b)
      segments.push_back({{a % 4, a / 4}, {b % 4, b / 4}}); // includes the segments that are a single point

  size_t wrong = 0;
  String first;
  for (const auto &[a, b] : segments) {
    const geometry::Line one(static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(b.x), static_cast<float>(b.y));
    for (const auto &[c, d] : segments) {
      const geometry::Line two(static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(d.x), static_cast<float>(d.y));
      const bool want = segmentsTouch(a, b, c, d);
      if (geometry::Intersect::Line_Line(&one, &two) != want && wrong++ == 0) {
        first = std::format("({},{})-({},{}) with ({},{})-({},{}) should be {}", a.x, a.y, b.x, b.y, c.x, c.y, d.x, d.y,
                            want);
      }
    }
  }
  INFO("first disagreement: ", first);
  CHECK(wrong == 0);
}

TEST_CASE("collision: a line exactly 1 wide is a plain segment") {
  const geometry::WidthLine thin = line(100, 100, 300, 100, 1);
  const Vec<geometry::Point> corners = geometry::Intersect::_Polygon_From_LineW(&thin);
  REQUIRE(corners.size() == 2);
  CHECK(corners[1].GetX() == 300);
  CHECK(corners[1].GetY() == 100);

  const geometry::Circle onIt(200, 102, 3), nearTheOrigin(20, 15, 3);
  CHECK(geometry::Intersect::LineW_Circle(&thin, &onIt));
  CHECK_FALSE(geometry::Intersect::LineW_Circle(&thin, &nearTheOrigin));
}

TEST_CASE("collision: a wide line with no length covers nothing") {
  // e.g. a loose laser on the frame it is fired, before its tail has left the head
  const geometry::WidthLine empty = line(100, 100, 100, 100, 10);
  const geometry::Circle onIt(100, 100, 5);
  CHECK_FALSE(geometry::Intersect::Circle_LineW(&onIt, &empty));
  CHECK_FALSE(geometry::Intersect::LineW_Circle(&empty, &onIt));
  CHECK_FALSE(lasersTouch(empty, line(0, 100, 200, 100, 10)));
  CHECK_FALSE(lasersTouch(empty, line(0, 100, 200, 100, 1)));
  CHECK_FALSE(lasersTouch(empty, line(-20, -20, 20, 20, 10))); // across the stage origin
  CHECK_FALSE(lasersTouch(empty, line(-20, 0, 20, 0, 1)));
}

TEST_CASE("collision: a wide line is a rectangle with flat ends") {
  const geometry::WidthLine laser = line(100, 100, 300, 100, 10);
  const auto hits = [&](const float x, const float y, const float r) {
    const geometry::Circle circle(x, y, r);
    return geometry::Intersect::Circle_LineW(&circle, &laser);
  };
  CHECK(hits(200, 108, 3.5f));
  CHECK_FALSE(hits(200, 108, 2.5f));
  CHECK(hits(303, 100, 3.5f));
  CHECK_FALSE(hits(305, 100, 4)); // no round cap
  CHECK(hits(303, 107, 4));       // 3.6 from the corner
  CHECK_FALSE(hits(304, 109, 4)); // 5.7 from the corner
}

TEST_CASE("collision: a segment with no length touches a circle that contains it") {
  const geometry::Line point(100, 100, 100, 100);
  const geometry::Circle around(102, 100, 3), apart(110, 100, 3);
  CHECK(geometry::Intersect::Circle_Line(&around, &point));
  CHECK_FALSE(geometry::Intersect::Circle_Line(&apart, &point));
}

TEST_CASE("collision: polygons are told apart left of and above the stage origin too") {
  // two triangles that only the slanted edges can separate, with every projection on those axes negative
  const Vec<geometry::Point> one{{-100, -100}, {-90, -100}, {-100, -90}};
  const Vec<geometry::Point> two{{-94, -94}, {-84, -94}, {-94, -84}};
  CHECK_FALSE(geometry::Intersect::Polygon_Polygon(&one, &two));
  CHECK_FALSE(geometry::Intersect::Polygon_Polygon(&two, &one));

  const Vec<geometry::Point> overlapping{{-97, -97}, {-87, -97}, {-97, -87}};
  CHECK(geometry::Intersect::Polygon_Polygon(&one, &overlapping));
}
