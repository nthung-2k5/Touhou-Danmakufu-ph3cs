// Rounded boxes (the rectangle and capsule hit areas): chosen cases, then random shapes held against the older circle and
// laser tests and against a slower second way of working out the same answer.
#include <doctest/doctest.h>

#include "danmakufu/geometry/Intersect.hpp"

#include <algorithm>
#include <limits>
#include <numbers>
#include <random>

using namespace danmakufu;

namespace {
bool circleHits(const geometry::RoundedBox &box, const float x, const float y, const float r) {
  const geometry::Circle circle(x, y, r);
  return geometry::Intersect::Circle_Box(&circle, &box);
}

// A second, slower way to the distance between two boxes without their radii: nothing if they overlap (an edge crosses an
// edge, or a corner lies inside), else the shortest distance between any two edges.
using Corners = Array<vec2, 4>;

Corners cornersOf(const geometry::RoundedBox &box) {
  const vec2 c = box.GetCenter(), u = box.GetAxis() * box.GetHalf().x, v = box.GetCrossAxis() * box.GetHalf().y;
  return {c + u + v, c - u + v, c - u - v, c + u - v};
}

bool insideConvex(const vec2 &p, const Corners &corners) {
  int positive = 0, negative = 0;
  for (size_t i = 0; i < 4; ++i) {
    const vec2 edge = corners[(i + 1) % 4] - corners[i], to = p - corners[i];
    const float cross = edge.x * to.y - edge.y * to.x;
    positive += cross > 0;
    negative += cross < 0;
  }
  return positive == 4 || negative == 4; // a flat box has no inside
}

float pointSegment(const vec2 &p, const vec2 &a, const vec2 &b) {
  const vec2 ab = b - a;
  const float lengthSq = glm::dot(ab, ab);
  const float t = lengthSq > 0 ? std::clamp(glm::dot(p - a, ab) / lengthSq, 0.f, 1.f) : 0.f;
  return glm::length(a + ab * t - p);
}

float referenceGap(const geometry::RoundedBox &a, const geometry::RoundedBox &b) {
  const Corners one = cornersOf(a), two = cornersOf(b);
  float gap = std::numeric_limits<float>::max();
  for (size_t i = 0; i < 4; ++i) {
    if (insideConvex(one[i], two) || insideConvex(two[i], one)) return 0.f;
    for (size_t j = 0; j < 4; ++j) {
      const geometry::Line first(one[i].x, one[i].y, one[(i + 1) % 4].x, one[(i + 1) % 4].y);
      const geometry::Line second(two[j].x, two[j].y, two[(j + 1) % 4].x, two[(j + 1) % 4].y);
      if (geometry::Intersect::Line_Line(&first, &second)) return 0.f;
      gap = std::min(gap, pointSegment(one[i], two[j], two[(j + 1) % 4]));
      gap = std::min(gap, pointSegment(two[j], one[i], one[(i + 1) % 4]));
    }
  }
  return gap;
}

struct Random {
  std::mt19937 engine{12345};
  float operator()(const float lo, const float hi) { return std::uniform_real_distribution<float>(lo, hi)(engine); }
  // capsules, rectangles, rounded rectangles and circles alike
  geometry::RoundedBox box() {
    const int kind = static_cast<int>(engine() % 4); // capsule, rectangle, rounded rectangle, circle
    const vec2 center{(*this)(0, 60), (*this)(0, 60)};
    const float angle = (*this)(0, 6.2831853f);
    const vec2 axis{std::cos(angle), std::sin(angle)};
    const float hx = kind == 3 ? 0.f : (*this)(0.5f, 20), hy = kind == 0 || kind == 3 ? 0.f : (*this)(0.5f, 10);
    const float radius = kind == 1 ? 0.f : (*this)(0.5f, 8);
    return geometry::RoundedBox(center, axis, vec2{hx, hy}, radius);
  }
};

// Closer to the edge than this, rounding may answer either way
constexpr float EDGE = 0.01f;
} // namespace

TEST_CASE("collision: a rectangle takes its size, its turn and its rounded corners") {
  const geometry::RoundedBox flat = geometry::RoundedBox::Rect(100, 100, 40, 10);
  CHECK(circleHits(flat, 123, 100, 3.5f));
  CHECK_FALSE(circleHits(flat, 123, 100, 2.5f));
  CHECK(circleHits(flat, 100, 108, 3.5f));
  CHECK_FALSE(circleHits(flat, 100, 108, 2.5f));
  CHECK(circleHits(flat, 119.5f, 104.5f, 0)); // right into the corner

  const geometry::RoundedBox rounded = geometry::RoundedBox::Rect(100, 100, 40, 10, 0, 5);
  CHECK(rounded.GetHalf().x == 15);
  CHECK(rounded.GetHalf().y == 0); // fully rounded: a capsule
  CHECK_FALSE(circleHits(rounded, 119.5f, 104.5f, 0)); // the corner is cut off
  CHECK(circleHits(rounded, 119.9f, 100, 0));          // but the size is the same
  CHECK(geometry::RoundedBox::Rect(100, 100, 40, 10, 0, 99).GetRadius() == 5); // no rounder than the shorter side allows

  const geometry::RoundedBox upright = geometry::RoundedBox::Rect(100, 100, 40, 10, std::numbers::pi_v<float> / 2);
  CHECK(circleHits(upright, 100, 119, 0));
  CHECK_FALSE(circleHits(upright, 119, 100, 0));

  const rect bounds = upright.GetBounds();
  CHECK(bounds.left() == doctest::Approx(95));
  CHECK(bounds.bottom() == doctest::Approx(120));
}

TEST_CASE("collision: a capsule is everything within its radius of a segment") {
  const geometry::RoundedBox capsule = geometry::RoundedBox::Capsule(100, 100, 130, 140, 5); // 50 long, at a slant
  CHECK(circleHits(capsule, 115, 120, 0));
  CHECK(circleHits(capsule, 97.01f, 96.01f, 0)); // just short of 5 beyond the first end: the ends are round
  CHECK_FALSE(circleHits(capsule, 96.9f, 95.9f, 0));
  CHECK(circleHits(capsule, 118.9f, 117.1f, 0)); // just short of 5 beside the middle
  CHECK_FALSE(circleHits(capsule, 119.2f, 116.8f, 0));

  const geometry::RoundedBox dot = geometry::RoundedBox::Capsule(100, 100, 100, 100, 5); // no length: a circle
  CHECK(circleHits(dot, 107, 100, 2.5f));
  CHECK_FALSE(circleHits(dot, 107, 100, 1.5f));
}

TEST_CASE("collision: the bounds of a rounded box hold all of it and no more") {
  Random random;
  for (int i = 0; i < 2000; ++i) {
    const geometry::RoundedBox box = random.box();
    const rect bounds = box.GetBounds();
    const Corners corners = cornersOf(box);
    float left = corners[0].x, right = corners[0].x, top = corners[0].y, bottom = corners[0].y;
    for (const vec2 &c : corners) {
      left = std::min(left, c.x), right = std::max(right, c.x);
      top = std::min(top, c.y), bottom = std::max(bottom, c.y);
    }
    CHECK(bounds.left() == doctest::Approx(left - box.GetRadius()).epsilon(1e-4));
    CHECK(bounds.right() == doctest::Approx(right + box.GetRadius()).epsilon(1e-4));
    CHECK(bounds.top() == doctest::Approx(top - box.GetRadius()).epsilon(1e-4));
    CHECK(bounds.bottom() == doctest::Approx(bottom + box.GetRadius()).epsilon(1e-4));
  }
}

TEST_CASE("collision: only a shape with an area is a hit area") {
  CHECK(geometry::RoundedBox::Rect(0, 0, 4, 4).HasArea());
  CHECK(geometry::RoundedBox::Capsule(0, 0, 9, 0, 1).HasArea());
  CHECK_FALSE(geometry::RoundedBox::Rect(0, 0, 4, 0).HasArea());
  CHECK_FALSE(geometry::RoundedBox::Rect(0, 0, -4, 4).HasArea());
  CHECK_FALSE(geometry::RoundedBox::Capsule(0, 0, 9, 0, 0).HasArea());
}

TEST_CASE("collision: a rounded box with no box answers as a circle does") {
  Random random;
  size_t wrong = 0, compared = 0;
  for (int i = 0; i < 100000; ++i) {
    const geometry::Circle a(random(0, 40), random(0, 40), random(0.5f, 12)), b(random(0, 40), random(0, 40), random(0.5f, 12));
    const float distance = std::hypot(a.GetX() - b.GetX(), a.GetY() - b.GetY());
    if (std::abs(distance - a.GetR() - b.GetR()) < EDGE) continue;
    const geometry::RoundedBox asBox(vec2{b.GetX(), b.GetY()}, vec2{0.6f, 0.8f}, vec2{0.f}, b.GetR());
    ++compared;
    wrong += geometry::Intersect::Circle_Box(&a, &asBox) != geometry::Intersect::Circle_Circle(&a, &b);
  }
  CHECK(compared > 99000);
  CHECK(wrong == 0);
}

TEST_CASE("collision: a rectangle answers as the laser of the same shape does, against circles and lasers") {
  Random random;
  size_t wrongCircle = 0, wrongLaser = 0, hitsCircle = 0, hitsLaser = 0, compared = 0;
  for (int i = 0; i < 100000; ++i) {
    const auto laser = [&] {
      const float x1 = random(0, 60), y1 = random(0, 60), x2 = random(0, 60), y2 = random(0, 60);
      return geometry::WidthLine(x1, y1, x2, y2, random(1.5f, 14));
    };
    const geometry::WidthLine one = laser(), two = laser();
    const auto asRect = [](const geometry::WidthLine &l) {
      const float dx = l.GetX2() - l.GetX1(), dy = l.GetY2() - l.GetY1();
      return geometry::RoundedBox::Rect((l.GetX1() + l.GetX2()) / 2, (l.GetY1() + l.GetY2()) / 2, std::hypot(dx, dy),
                                l.GetWidth(), std::atan2(dy, dx));
    };
    const geometry::RoundedBox box = asRect(one);
    const float cx = random(0, 60), cy = random(0, 60), cr = random(0.5f, 8);
    const geometry::Circle circle(cx, cy, cr);

    // leave out the cases a hair from the edge, judged by growing and shrinking the circle and the other laser
    const geometry::Circle bigger(cx, cy, cr + EDGE), smaller(cx, cy, cr - EDGE);
    if (geometry::Intersect::Circle_LineW(&bigger, &one) == geometry::Intersect::Circle_LineW(&smaller, &one)) {
      const bool want = geometry::Intersect::Circle_LineW(&circle, &one);
      hitsCircle += want;
      wrongCircle += geometry::Intersect::Circle_Box(&circle, &box) != want;
    }
    geometry::WidthLine wider = two, narrower = two;
    wider.SetWidth(two.GetWidth() + EDGE);
    narrower.SetWidth(two.GetWidth() - EDGE);
    if (geometry::Intersect::LineW_LineW(&one, &wider) == geometry::Intersect::LineW_LineW(&one, &narrower)) {
      const bool want = geometry::Intersect::LineW_LineW(&one, &two);
      const geometry::RoundedBox other = asRect(two);
      hitsLaser += want;
      wrongLaser += geometry::Intersect::Box_LineW(&box, &two) != want;
      wrongLaser += geometry::Intersect::Box_Box(&box, &other) != want;
      ++compared;
    }
  }
  CHECK(compared > 99000);
  CHECK(hitsCircle > 5000); // both answers occur often enough to mean something
  CHECK(hitsLaser > 5000);
  CHECK(wrongCircle == 0);
  CHECK(wrongLaser == 0);
}

TEST_CASE("collision: rounded boxes of every kind agree with the distance worked out edge by edge") {
  Random random;
  size_t wrong = 0, hits = 0, compared = 0, apartButWithinReach = 0;
  for (int i = 0; i < 200000; ++i) {
    const geometry::RoundedBox a = random.box(), b = random.box();
    const float gap = referenceGap(a, b), reach = a.GetRadius() + b.GetRadius();
    if (gap > 0 && std::abs(gap - reach) < EDGE) continue;
    const bool want = gap <= reach;
    ++compared;
    hits += want;
    apartButWithinReach += want && gap > 0;
    wrong += geometry::Intersect::Box_Box(&a, &b) != want;
    wrong += geometry::Intersect::Box_Box(&b, &a) != want;
  }
  CHECK(compared > 190000);
  CHECK(hits > 10000);
  CHECK(hits < compared - 10000);
  CHECK(apartButWithinReach > 1000); // the part only the radii decide is well covered
  CHECK(wrong == 0);
}

TEST_CASE("collision: a box and a line treat a thin or empty line as two lines would") {
  const geometry::RoundedBox box = geometry::RoundedBox::Rect(100, 100, 20, 20);
  const auto touches = [&](const float x1, const float y1, const float x2, const float y2, const float width) {
    const geometry::WidthLine line(x1, y1, x2, y2, width);
    return geometry::Intersect::Box_LineW(&box, &line);
  };
  CHECK(touches(50, 100, 150, 100, 1)); // a segment straight through
  CHECK_FALSE(touches(50, 111, 150, 111, 1));
  CHECK(touches(50, 111, 150, 111, 4));          // 4 wide reaches the edge
  CHECK_FALSE(touches(100, 100, 100, 100, 10)); // a wide line with no length
  CHECK(touches(100, 100, 100, 100, 1));        // a thin one is a point
}
