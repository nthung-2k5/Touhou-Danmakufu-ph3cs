#include "danmakufu/script/PrimitiveObjects.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/graphics/Vertex.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"

#include <algorithm>

using namespace danmakufu;
using namespace danmakufu::script;

//****************************************************************************
// PrimitiveObject
//****************************************************************************
PrimitiveObject::PrimitiveObject() {
  angX_ = vec2(1, 0);
  angY_ = vec2(1, 0);
  angZ_ = vec2(1, 0);
}

void PrimitiveObject::Clone(ObjectBase *_src) {
  DrawableObject::Clone(_src);

  auto src = (PrimitiveObject *)_src;

  angX_ = src->angX_;
  angY_ = src->angY_;
  angZ_ = src->angZ_;
}

void PrimitiveObject::SetAngleX(float x) {
  x = static_cast<float>(Math::DegreeToRadian(x));
  if (angle_.x != x) {
    angle_.x = x;
    angX_ = vec2(cosf(-x), sinf(-x));
  }
}

void PrimitiveObject::SetAngleY(float y) {
  y = static_cast<float>(Math::DegreeToRadian(y));
  if (angle_.y != y) {
    angle_.y = y;
    angY_ = vec2(cosf(-y), sinf(-y));
  }
}

void PrimitiveObject::SetAngleZ(float z) {
  z = static_cast<float>(Math::DegreeToRadian(z));
  if (angle_.z != z) {
    angle_.z = z;
    angZ_ = vec2(cosf(-z), sinf(-z));
  }
}

//****************************************************************************
// PrimitiveObject2D
//****************************************************************************
PrimitiveObject2D::PrimitiveObject2D() {
  typeObject_ = TypeObject::Primitive2D;
  mRenderObject = std::make_unique<MeshPrimitive2D>();
  mRenderObject->setParentReference(this);

  bZWrite_ = false;
  bZTest_ = false;
}

void PrimitiveObject2D::SetPrimitiveType(PrimitiveType type) {
  if (MeshPrimitive2D *obj = GetRenderObject()) obj->primitiveType(type);
}

PrimitiveType PrimitiveObject2D::GetPrimitiveType() {
  MeshPrimitive2D *obj = GetRenderObject();
  return obj ? obj->primitiveType() : PrimitiveType::TriangleList;
}

void PrimitiveObject2D::SetVertexCount(size_t count) {
  if (MeshPrimitive2D *obj = GetRenderObject()) obj->vertexCount(count);
}

size_t PrimitiveObject2D::GetVertexCount() {
  MeshPrimitive2D *obj = GetRenderObject();
  return obj ? obj->vertexCount() : 0;
}

void PrimitiveObject2D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<ArgbColor>(std::clamp(g, 0, 255)) << 8) | static_cast<ArgbColor>(std::clamp(b, 0, 255));
}

void PrimitiveObject2D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(std::clamp(alpha, 0, 255)) << 24);
}

bool PrimitiveObject2D::IsValidVertexIndex(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  return obj && index < obj->vertexCount();
}

void PrimitiveObject2D::SetVertexPosition(size_t index, float x, float y, float z) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->position = vec3(x, y, z);
    obj->markDirty();
  }
}

void PrimitiveObject2D::SetVertexUV(size_t index, float u, float v) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->texCoord = vec2(u, v);
    obj->markDirty();
  }
}

void PrimitiveObject2D::SetVertexAlpha(size_t index, int alpha) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->color.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
    obj->markDirty();
  }
}

void PrimitiveObject2D::SetVertexColor(size_t index, int r, int g, int b) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->color.r() = static_cast<u8>(std::clamp(r, 0, 255));
    vert->color.g() = static_cast<u8>(std::clamp(g, 0, 255));
    vert->color.b() = static_cast<u8>(std::clamp(b, 0, 255));
    obj->markDirty();
  }
}

ArgbColor PrimitiveObject2D::GetVertexColor(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return 0xffffffff;
  Vertex2D *vert = obj->vertex(index);
  return vert ? ColorMath::ColorToARGB(vert->color) : 0xffffffff;
}

vec3 PrimitiveObject2D::GetVertexPosition(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return vec3(0, 0, 0);
  Vertex2D *vert = obj->vertex(index);
  if (!vert) return vec3(0, 0, 0);
  return vec3(vert->position.x, vert->position.y, vert->position.z);
}

void PrimitiveObject2D::SetPermitCamera(bool bPermit) {
  // No per-object camera toggle in the OpenGL renderer - RenderContext::camera2D is applied
  // uniformly to every Vertex2D-format draw within a layer (graphics/RenderObject.hpp).
  // Documented no-op; breaking change accepted per the M2 plan.
}

//****************************************************************************
// SpriteObject2D
//****************************************************************************
SpriteObject2D::SpriteObject2D() {
  typeObject_ = TypeObject::Sprite2D;
  mRenderObject = std::make_unique<Sprite2D>();
  mRenderObject->setParentReference(this);
}

//****************************************************************************
// SpriteListObject2D
//****************************************************************************
SpriteListObject2D::SpriteListObject2D() {
  typeObject_ = TypeObject::SpriteList2D;
  mRenderObject = std::make_unique<SpriteList2D>();
  mRenderObject->setParentReference(this);
}

void SpriteListObject2D::SetRenderState() {
  PrimitiveObject2D::SetRenderState();

  if (SpriteList2D *obj = GetSpritePointer()) {
    obj->transform.position = vec3{0.f};
    obj->transform.angle = vec3{0.f};
    obj->transform.scale = vec3{1.f};
    obj->color = u8color4{255, 255, 255, 255};
  }
}

void SpriteListObject2D::CleanUp() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->clear();
}

void SpriteListObject2D::SetColor(int r, int g, int b) {
  SpriteList2D *obj = GetSpritePointer();
  if (!obj) return;
  u8color4 c(
    static_cast<u8>(std::clamp(r, 0, 255)),
    static_cast<u8>(std::clamp(g, 0, 255)),
    static_cast<u8>(std::clamp(b, 0, 255)),
    static_cast<u8>((color_ >> 24) & 0xff)
  );
  color_ = ColorMath::ColorToARGB(c);
  obj->spriteColor(c);
}

void SpriteListObject2D::SetAlpha(int alpha) {
  SpriteList2D *obj = GetSpritePointer();
  if (!obj) return;
  u8color4 c = ColorMath::ARGBToColor(color_);
  c.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
  color_ = ColorMath::ColorToARGB(c);
  obj->spriteColor(c);
}

void SpriteListObject2D::AddVertex() {
  // SpriteList2D::addSprite only supports a Z-axis rotation per sprite, unlike the old
  // angX_/angY_/angZ_ interpolated-triple-angle scheme - breaking change accepted per plan.
  if (SpriteList2D *obj = GetSpritePointer())
    obj->addSprite(vec3(position_.x, position_.y, position_.z), angle_.z, vec3(scale_.x, scale_.y, scale_.z));
}

void SpriteListObject2D::CloseVertex() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->closeVertex();

  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);
}

void SpriteListObject2D::ClearVertexCount() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->clear();

  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);
}

//****************************************************************************
// PrimitiveObject3D
//****************************************************************************
PrimitiveObject3D::PrimitiveObject3D() {
  typeObject_ = TypeObject::Primitive3D;
  mRenderObject = std::make_unique<MeshPrimitive3D>();
  mRenderObject->setParentReference(this);
  bZWrite_ = false;
  bZTest_ = true;
  bFogEnable_ = true;
}

void PrimitiveObject3D::SetRenderState() {
  // The old D3D9 code refreshed a per-frame objRender_->SetRelativeMatrix(mesh->
  // GetAnimationMatrix(...)) here so a relative object could track an attachment point on an
  // animated mesh. Mesh (graphics/Mesh.hpp) has no bones/animation - it's static
  // Assimp-imported geometry - so there is no animation matrix to refresh. A relative
  // MeshObject still composes correctly via the base class's generic
  // Transform::relativeMatrix handling below, just against the mesh's plain
  // position/angle/scale rather than any per-bone transform.
  DrawableObject::SetRenderState();
}

void PrimitiveObject3D::SetPrimitiveType(PrimitiveType type) {
  if (MeshPrimitive3D *obj = GetRenderObject()) obj->primitiveType(type);
}

PrimitiveType PrimitiveObject3D::GetPrimitiveType() {
  MeshPrimitive3D *obj = GetRenderObject();
  return obj ? obj->primitiveType() : PrimitiveType::TriangleList;
}

void PrimitiveObject3D::SetVertexCount(size_t count) {
  if (MeshPrimitive3D *obj = GetRenderObject()) obj->vertexCount(count);
}

size_t PrimitiveObject3D::GetVertexCount() {
  MeshPrimitive3D *obj = GetRenderObject();
  return obj ? obj->vertexCount() : 0;
}

void PrimitiveObject3D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<ArgbColor>(std::clamp(g, 0, 255)) << 8) | static_cast<ArgbColor>(std::clamp(b, 0, 255));
}

void PrimitiveObject3D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(std::clamp(alpha, 0, 255)) << 24);
}

bool PrimitiveObject3D::IsValidVertexIndex(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  return obj && index < obj->vertexCount();
}

void PrimitiveObject3D::SetVertexPosition(size_t index, float x, float y, float z) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->position = vec3(x, y, z);
    obj->markDirty();
  }
}

void PrimitiveObject3D::SetVertexUV(size_t index, float u, float v) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->texCoord = vec2(u, v);
    obj->markDirty();
  }
}

void PrimitiveObject3D::SetVertexAlpha(size_t index, int alpha) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->color.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
    obj->markDirty();
  }
}

void PrimitiveObject3D::SetVertexColor(size_t index, int r, int g, int b) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->color.r() = static_cast<u8>(std::clamp(r, 0, 255));
    vert->color.g() = static_cast<u8>(std::clamp(g, 0, 255));
    vert->color.b() = static_cast<u8>(std::clamp(b, 0, 255));
    obj->markDirty();
  }
}

ArgbColor PrimitiveObject3D::GetVertexColor(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return 0xffffffff;
  Vertex3D *vert = obj->vertex(index);
  return vert ? ColorMath::ColorToARGB(vert->color) : 0xffffffff;
}

vec3 PrimitiveObject3D::GetVertexPosition(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return vec3(0, 0, 0);
  Vertex3D *vert = obj->vertex(index);
  if (!vert) return vec3(0, 0, 0);
  return vec3(vert->position.x, vert->position.y, vert->position.z);
}

//****************************************************************************
// SpriteObject3D
//****************************************************************************
SpriteObject3D::SpriteObject3D() {
  typeObject_ = TypeObject::Sprite3D;
  mRenderObject = std::make_unique<Sprite3D>();
  mRenderObject->setParentReference(this);
}

//****************************************************************************
// TrajectoryObject3D
//****************************************************************************
TrajectoryObject3D::TrajectoryObject3D() {
  typeObject_ = TypeObject::Trajectory3D;
  mRenderObject = std::make_unique<MeshPrimitive3D>();
  mRenderObject->setParentReference(this);
  if (MeshPrimitive3D *obj = GetRenderObject()) obj->primitiveType(PrimitiveType::LineStrip);
  color_ = 0xffffffff;
}

void TrajectoryObject3D::Work() {
  vec3 point = vec3(position_.x, position_.y, position_.z);

  if (auto relative = objRelative_.lock()) {
    relative->SetRenderState(); // force a fresh transform before sampling it, see class comment
    if (const Option<mat4> relMat = relative->GetCurrentTransformMatrix()) {
      point = vec3(*relMat * vec4(point, 1.0f));
    }
  }

  points_.push_back(point);
  rebuildMesh();
}

void TrajectoryObject3D::SetRenderState() {
  if (!mRenderObject) return;

  // See class comment: points_ already holds absolute world-space positions, so the generic
  // position_/angle_/scale_/relativeMatrix sync (DrawableObject::SetRenderState()) must
  // NOT run here - it would displace the whole trail by this object's own transform on top of
  // what's already baked into the vertices.
  mRenderObject->transform = Transform{};

  mRenderObject->color = ColorMath::ARGBToColor(color_);
  mRenderObject->blendMode = typeBlend_;
  mRenderObject->cullMode = modeCulling_;
  mRenderObject->depthTest = bZTest_;
  mRenderObject->depthWrite = bZWrite_;
  mRenderObject->invertRGB = (typeBlend_ == BlendMode::ALPHA_INV);
  mRenderObject->minFilter = filterMin_;
  mRenderObject->magFilter = filterMag_;
  mRenderObject->mipFilter = filterMip_;
}

void TrajectoryObject3D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<ArgbColor>(std::clamp(g, 0, 255)) << 8) | static_cast<ArgbColor>(std::clamp(b, 0, 255));
}

void TrajectoryObject3D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(std::clamp(alpha, 0, 255)) << 24);
}

void TrajectoryObject3D::SetInitialLine(const vec3 &pos1, const vec3 &pos2) {
  points_.clear();
  points_.emplace_back(pos1.x, pos1.y, pos1.z);
  points_.emplace_back(pos2.x, pos2.y, pos2.z);
  rebuildMesh();
}

void TrajectoryObject3D::SetAlphaVariation(const float variation) {
  alphaVariation_ = std::clamp(variation, 0.0f, 1.0f);
  rebuildMesh();
}

void TrajectoryObject3D::SetComplementCount(const int count) {
  complementCount_ = std::max(count, 0);
  rebuildMesh();
}

namespace {
// Clamped Catmull-Rom spline through p1..p2 (p0/p3 are the neighboring control points; the
// caller duplicates the first/last recorded point at the history's ends so the curve's own
// endpoints aren't pulled inward).
vec3 CatmullRom(const vec3 &p0, const vec3 &p1, const vec3 &p2, const vec3 &p3, const float t) {
  const float t2 = t * t;
  const float t3 = t2 * t;
  return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}
} // namespace

// Rebuilds the owned mesh's line-strip vertex/index buffers from points_, inserting
// complementCount_ Catmull-Rom sub-points between each recorded pair for smoothness and fading
// per-vertex alpha from fully opaque at the newest (head) point toward alphaVariation_'s floor
// at the oldest (tail) point. Vertex color carries ONLY the alpha fade (RGB left white) - the
// object's actual color/base-alpha tint comes from RenderObject::color (set generically in
// SetRenderState() from color_), which multiplies vertex color in the shader; baking both here
// would apply the tint twice.
void TrajectoryObject3D::rebuildMesh() {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;

  if (points_.size() < 2) {
    obj->vertexCount(0);
    obj->indices({});
    return;
  }

  Vec<vec3> path;
  if (complementCount_ <= 0 || points_.size() < 3) {
    path = points_;
  } else {
    path.push_back(points_.front());
    for (size_t i = 0; i + 1 < points_.size(); ++i) {
      const vec3 &p0 = points_[i == 0 ? i : i - 1];
      const vec3 &p1 = points_[i];
      const vec3 &p2 = points_[i + 1];
      const vec3 &p3 = points_[i + 2 < points_.size() ? i + 2 : i + 1];
      for (int step = 1; step <= complementCount_; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(complementCount_ + 1);
        path.push_back(CatmullRom(p0, p1, p2, p3, t));
      }
      path.push_back(p2);
    }
  }

  obj->vertexCount(path.size());
  for (size_t i = 0; i < path.size(); ++i) {
    const float t = path.size() > 1 ? static_cast<float>(i) / static_cast<float>(path.size() - 1) : 1.0f;
    const float alphaScale = 1.0f - alphaVariation_ * (1.0f - t);
    if (Vertex3D *vert = obj->vertex(i)) {
      vert->position = path[i];
      vert->color = u8color4(255, 255, 255, static_cast<u8>(std::clamp(255.0f * alphaScale, 0.0f, 255.0f)));
      vert->texCoord = vec2(t, 0.0f);
      vert->normal = vec3(0.0f, 0.0f, 1.0f);
    }
  }

  Vec<u16> indices(path.size());
  for (size_t i = 0; i < path.size(); ++i) indices[i] = static_cast<u16>(i);
  obj->indices(indices);
}

//****************************************************************************
// ParticleListObject2D
//****************************************************************************
ParticleListObject2D::ParticleListObject2D() {
  typeObject_ = TypeObject::ParticleList2D;
  mRenderObject = std::make_unique<ParticleList2D>();
  mRenderObject->setParentReference(this);
}

void ParticleListObject2D::CleanUp() {
  if (ParticleList2D *obj = GetParticlePointer()) obj->clearInstances();
}

//****************************************************************************
// ParticleListObject3D
//****************************************************************************
ParticleListObject3D::ParticleListObject3D() {
  typeObject_ = TypeObject::ParticleList3D;
  mRenderObject = std::make_unique<ParticleList3D>();
  mRenderObject->setParentReference(this);
}

void ParticleListObject3D::CleanUp() {
  if (ParticleList3D *obj = GetParticlePointer()) obj->clearInstances();
}
