#pragma once

#include "Core/Math.hpp"

namespace danmakufu {
//*******************************************************************
// Shape collisions
//	Evicted from Graphics/Types.hpp (collision geometry, not rendering) and
//	ported from D3DXVECTOR2/3 to glm. Bounds use `rect` (position+size, see
//	Core/Math.hpp's glm::trect) rather than the legacy left/top/right/bottom
//	DxRect - callers comparing against the old DxRect should use rect::min()/
//	max() instead of .left/.top/.right/.bottom.
//*******************************************************************
class DxPoint;

class DxShapeBase {
public:
  DxShapeBase() = default;
  virtual ~DxShapeBase() = default;

  virtual rect GetBounds() const = 0;
};

class DxPoint : public DxShapeBase {
  // glm's vec2 is uninitialised by default: a circle built without coordinates (a shot data "collision = (r)") must sit at the origin
  vec2 pos_{0.f, 0.f};

public:
  DxPoint() = default;

  DxPoint(const float x, const float y) : pos_(x, y) {}

  float GetX() const { return pos_.x; }

  void SetX(const float x) { pos_.x = x; }

  float GetY() const { return pos_.y; }

  void SetY(const float y) { pos_.y = y; }

  rect GetBounds() const override { return rect{pos_, vec2{0.f}}; }
};

class DxCircle : public DxPoint {
  float r_{0.f};

public:
  DxCircle() = default;

  DxCircle(const float x, const float y, const float r) : DxPoint(x, y), r_(r) {}

  float GetR() const { return r_; }

  void SetR(const float r) { r_ = r; }

  rect GetBounds() const override {
    const vec2 center{GetX(), GetY()};
    return rect{center - r_, vec2{r_ * 2.f}};
  }
};

class DxEllipse : public DxPoint {
  float a_{0.f}, b_{0.f};

public:
  DxEllipse() = default;

  DxEllipse(const float x, const float y, const float a, const float b) : DxPoint(x, y), a_(a), b_(b) {}

  float GetA() const { return a_; }

  void SetA(const float a) { a_ = a; }

  float GetB() const { return b_; }

  void SetB(const float b) { b_ = b; }

  rect GetBounds() const override {
    const vec2 center{GetX(), GetY()};
    return rect{center - vec2{a_, b_}, vec2{a_ * 2.f, b_ * 2.f}};
  }
};

class DxLine : public DxShapeBase {
  DxPoint p1_, p2_;

public:
  DxLine() = default;

  DxLine(const float x1, const float y1, const float x2, const float y2) : p1_(x1, y1), p2_(x2, y2) {}

  void SetX1(const float x) { p1_.SetX(x); }

  float GetX1() const { return p1_.GetX(); }

  void SetY1(const float y) { p1_.SetY(y); }

  float GetY1() const { return p1_.GetY(); }

  void SetX2(const float x) { p2_.SetX(x); }

  float GetX2() const { return p2_.GetX(); }

  void SetY2(const float y) { p2_.SetY(y); }

  float GetY2() const { return p2_.GetY(); }

  rect GetBounds() const override {
    vec2 lo{std::min(GetX1(), GetX2()), std::min(GetY1(), GetY2())};
    vec2 hi{std::max(GetX1(), GetX2()), std::max(GetY1(), GetY2())};
    return rect{lo, hi - lo};
  }
};

class DxWidthLine : public DxLine {
  float w_{0.f};

public:
  DxWidthLine() = default;

  DxWidthLine(const float x1, const float y1, const float x2, const float y2, const float w)
      : DxLine(x1, y1, x2, y2), w_(w) {}

  void SetWidth(const float w) { w_ = w; }

  float GetWidth() const { return w_; }

  rect GetBounds() const override {
    rect bounds = DxLine::GetBounds();
    bounds.expand(w_ * 0.5f);
    return bounds;
  }
};

class DxRegularPolygon : public DxCircle {
  size_t side_{1};
  float ang_{0.f};

public:
  DxRegularPolygon() = default;

  DxRegularPolygon(const float x, const float y, const float r, const size_t s, const float a)
      : DxCircle(x, y, r), side_(s), ang_(a) {}

  void SetSide(const size_t s) { side_ = s; }

  size_t GetSide() const { return side_; }

  void SetAngle(const float a) { ang_ = a; }

  float GetAngle() const { return ang_; }
};

// A box turned to an axis, with a radius added all round: everything within `radius` of the box. One shape for what hit
// areas need beyond circles and lasers - a rectangle (no radius), a capsule (a box with no height: the points within
// `radius` of a segment) and a rectangle with rounded corners.
class DxRoundedBox : public DxShapeBase {
  vec2 center_{0.f, 0.f};
  vec2 axis_{1.f, 0.f}; // unit: the direction half_.x runs along; half_.y runs across it
  vec2 half_{0.f, 0.f};
  float radius_{0.f};

public:
  DxRoundedBox() = default;

  DxRoundedBox(const vec2 &center, const vec2 &axis, const vec2 &half, const float radius)
      : center_(center), axis_(axis), half_(half), radius_(radius) {}

  // The points within `radius` of the segment (x1, y1)-(x2, y2)
  static DxRoundedBox Capsule(const float x1, const float y1, const float x2, const float y2, const float radius) {
    const vec2 from{x1, y1}, to{x2, y2};
    const float length = glm::length(to - from);
    const vec2 axis = length > 0.f ? (to - from) / length : vec2{1.f, 0.f};
    return DxRoundedBox((from + to) * 0.5f, axis, vec2{length * 0.5f, 0.f}, std::max(radius, 0.f));
  }

  // A width x height rectangle about (x, y), its width running along `angle` (radians). The corners are rounded within that
  // size, by at most half the shorter side.
  static DxRoundedBox Rect(const float x, const float y, const float width, const float height, const float angle = 0.f,
                           const float cornerRadius = 0.f) {
    const vec2 half{std::max(width, 0.f) * 0.5f, std::max(height, 0.f) * 0.5f};
    const float corner = std::clamp(cornerRadius, 0.f, std::min(half.x, half.y));
    return DxRoundedBox(vec2{x, y}, vec2{std::cos(angle), std::sin(angle)}, half - corner, corner);
  }

  const vec2 &GetCenter() const { return center_; }
  void SetCenter(const vec2 &center) { center_ = center; }

  const vec2 &GetAxis() const { return axis_; }
  vec2 GetCrossAxis() const { return vec2{-axis_.y, axis_.x}; }

  const vec2 &GetHalf() const { return half_; }

  float GetRadius() const { return radius_; }

  // A rectangle with a side of no length has no area, and like a circle of no radius it is not a hit area
  bool HasArea() const { return radius_ > 0.f || (half_.x > 0.f && half_.y > 0.f); }

  rect GetBounds() const override {
    const vec2 extent = glm::abs(axis_) * half_.x + glm::abs(GetCrossAxis()) * half_.y + radius_;
    return rect{center_ - extent, extent * 2.f};
  }
};

class DxLine3D : public DxShapeBase {
  Array<vec3, 2> vertex_{};

public:
  DxLine3D() = default;

  DxLine3D(const vec3 &p1, const vec3 &p2) : vertex_{p1, p2} {}

  vec3 &GetPosition(const size_t index) { return vertex_[index]; }

  vec3 &GetPosition1() { return vertex_[0]; }

  vec3 &GetPosition2() { return vertex_[1]; }

  rect GetBounds() const override { return rect{}; }
};

class DxTriangle3D : public DxShapeBase {
  Array<vec3, 3> vertex_{};
  vec3 normal_{0.f};

  void Compute() {
    const vec3 e0 = glm::normalize(vertex_[1] - vertex_[0]);
    const vec3 e1 = glm::normalize(vertex_[2] - vertex_[1]);
    normal_ = glm::normalize(glm::cross(e0, e1));
  }

public:
  DxTriangle3D() = default;

  DxTriangle3D(const vec3 &p1, const vec3 &p2, const vec3 &p3) : vertex_{p1, p2, p3} { Compute(); }

  vec3 &GetPosition(const size_t index) { return vertex_[index]; }

  vec3 &GetPosition1() { return vertex_[0]; }

  vec3 &GetPosition2() { return vertex_[1]; }

  vec3 &GetPosition3() { return vertex_[2]; }

  vec3 &GetNormal() { return normal_; }

  float GetArea() const {
    const vec3 ab = vertex_[0] - vertex_[1];
    const vec3 ac = vertex_[0] - vertex_[2];
    return std::abs(0.5f * glm::length(glm::cross(ab, ac)));
  }

  rect GetBounds() const override { return rect{}; }
};
} // namespace danmakufu
