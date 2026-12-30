#include "danmakufu/interop/PrimitiveInterop.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Mesh.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/Vertex.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/interop/InteropSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

#include <cmath>

using namespace danmakufu;
using namespace danmakufu::interop;

namespace {
script::SpriteObject2D *getSprite2D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject2D *>(getObject(handle));
}

script::SpriteObject3D *getSprite3D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject3D *>(getObject(handle));
}

script::SpriteListObject2D *getSpriteList2D(const int32_t handle) {
  return dynamic_cast<script::SpriteListObject2D *>(getObject(handle));
}

script::ParticleListObject2D *getParticleList2D(const int32_t handle) {
  return dynamic_cast<script::ParticleListObject2D *>(getObject(handle));
}

script::ParticleListObject3D *getParticleList3D(const int32_t handle) {
  return dynamic_cast<script::ParticleListObject3D *>(getObject(handle));
}

script::TrajectoryObject3D *getTrajectory3D(const int32_t handle) {
  return dynamic_cast<script::TrajectoryObject3D *>(getObject(handle));
}

// The scripts send the numbers of the engine's own enums (graphics/RenderState.hpp); any other number is the default
PrimitiveType toPrimitiveType(const int32_t code) {
  return code >= 0 && code <= static_cast<int32_t>(PrimitiveType::TriangleStrip) ? static_cast<PrimitiveType>(code) : PrimitiveType::TriangleList;
}
} // namespace

int32_t Dnh_Primitive_GetVertex(const int32_t handle, const int32_t index, double *out) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj || !out || index < 0 || !obj->IsValidVertexIndex(static_cast<size_t>(index))) return 0;
  const vec3 position = obj->GetVertexPosition(static_cast<size_t>(index));
  const ArgbColor color = obj->GetVertexColor(static_cast<size_t>(index));
  out[0] = position.x;
  out[1] = position.y;
  out[2] = position.z;
  out[3] = (color >> 24) & 0xFF;
  out[4] = (color >> 16) & 0xFF;
  out[5] = (color >> 8) & 0xFF;
  out[6] = color & 0xFF;
  return 1;
}

//****************************************************************************
// Tier 3: Sprite2D
//****************************************************************************
int32_t Dnh_Sprite2D_Create() {
  auto obj = std::make_shared<script::SpriteObject2D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Sprite2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_Sprite2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite2D_SetDestCenter(const int32_t handle) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationCenter();
  }
}

int32_t Dnh_Sprite_GetRects(const int32_t handle, double *out) {
  if (!out) return 0;
  const auto write = [&](const auto *sprite) -> int32_t {
    if (!sprite) return 0;
    const Texture *texture = sprite->material.texture.get();
    const rect source = sprite->rects().sourceOn(texture);
    const rect destination = sprite->rects().destinationOn(texture);
    const Array<double, 8> values{
      static_cast<double>(source.x()), static_cast<double>(source.y()), static_cast<double>(source.width()),
      static_cast<double>(source.height()), destination.x(), destination.y(), destination.width(), destination.height()};
    ranges::copy(values, out);
    return 1;
  };
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) return write(sprite->GetSpritePointer());
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) return write(sprite->GetSpritePointer());
  if (script::SpriteListObject2D *list = getSpriteList2D(handle)) return write(list->GetSpritePointer());
  return 0;
}

//****************************************************************************
// Tier 3: Sprite3D
//****************************************************************************
int32_t Dnh_Sprite3D_Create() {
  auto obj = std::make_shared<script::SpriteObject3D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Sprite3D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_Sprite3D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetSourceDestRect(
  const int32_t handle, const float x, const float y, const float w, const float h
) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->sourceDestRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetBillboard(const int32_t handle, const int32_t enable) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->billboardMode(enable != 0);
  }
}

//****************************************************************************
// Tier 3: Primitive2D/3D
//****************************************************************************
int32_t Dnh_Primitive2D_Create() {
  auto obj = std::make_shared<script::PrimitiveObject2D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

int32_t Dnh_Primitive3D_Create() {
  auto obj = std::make_shared<script::PrimitiveObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Primitive_SetPrimitiveType(const int32_t handle, const int32_t primitiveType) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetPrimitiveType(toPrimitiveType(primitiveType));
}

void Dnh_Primitive_SetVertexCount(const int32_t handle, const int32_t count) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexCount(static_cast<size_t>(count));
}

void Dnh_Primitive_SetVertexPosition(
  const int32_t handle, const int32_t index, const float x, const float y, const float z
) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) {
    obj->SetVertexPosition(static_cast<size_t>(index), x, y, z);
  }
}

void Dnh_Primitive_SetVertexUV(const int32_t handle, const int32_t index, const float u, const float v) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexUV(static_cast<size_t>(index), u, v);
}

void Dnh_Primitive_SetVertexColor(
  const int32_t handle, const int32_t index, const int32_t r, const int32_t g, const int32_t b
) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexColor(static_cast<size_t>(index), r, g, b);
}

void Dnh_Primitive_SetVertexAlpha(const int32_t handle, const int32_t index, const int32_t alpha) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexAlpha(static_cast<size_t>(index), alpha);
}

namespace {
// The vertex list of a primitive the script made (ObjPrim2D / ObjPrim3D), as one of the two mesh kinds; f is called with it.
template <class F> auto withMesh(const int32_t handle, F &&f) -> decltype(f(std::declval<MeshPrimitive2D &>())) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  RenderObject *render = obj ? obj->GetOwnedRenderObject() : nullptr;
  if (auto *mesh = dynamic_cast<MeshPrimitive2D *>(render)) return f(*mesh);
  if (auto *mesh = dynamic_cast<MeshPrimitive3D *>(render)) return f(*mesh);
  return {};
}

constexpr int32_t vertexAttributeWidth(const int32_t attribute) {
  switch (attribute) {
  case 0: return 3; // position
  case 1: return 2; // texture coordinates
  case 2: return 4; // colour and alpha
  case 3: return 3; // normal
  default: return 0;
  }
}

u8 colorPart(const float value) { return static_cast<u8>(std::clamp(std::lround(value), 0L, 255L)); }
} // namespace

int32_t Dnh_Primitive_SetVertexData(
  const int32_t handle, const int32_t attribute, const int32_t start, const float *values, const int32_t count
) {
  const int32_t width = vertexAttributeWidth(attribute);
  if (width == 0 || start < 0 || !values || count < width) return 0;
  return withMesh(handle, [&]<class Mesh>(Mesh &mesh) -> int32_t {
    constexpr bool is3D = std::same_as<Mesh, MeshPrimitive3D>;
    if (attribute == 3 && !is3D) return 0;
    const size_t first = static_cast<size_t>(start);
    const size_t wanted = static_cast<size_t>(count / width);
    const size_t n = first < mesh.vertexCount() ? std::min(wanted, mesh.vertexCount() - first) : 0;
    for (size_t i = 0; i < n; ++i) {
      auto &vertex = *mesh.vertex(first + i);
      const float *v = values + i * width;
      switch (attribute) {
      case 0: vertex.position = vec3(v[0], v[1], v[2]); break;
      case 1: vertex.texCoord = vec2(v[0], v[1]); break;
      case 2: vertex.color = u8color4(colorPart(v[0]), colorPart(v[1]), colorPart(v[2]), colorPart(v[3])); break;
      default:
        if constexpr (is3D) vertex.normal = vec3(v[0], v[1], v[2]);
        break;
      }
    }
    if (n > 0) mesh.markDirty();
    return static_cast<int32_t>(n);
  });
}

int32_t Dnh_Primitive_GetVertexData(
  const int32_t handle, const int32_t attribute, const int32_t start, float *out, const int32_t capacity
) {
  const int32_t width = vertexAttributeWidth(attribute);
  if (width == 0 || start < 0 || !out || capacity < width) return 0;
  return withMesh(handle, [&]<class Mesh>(Mesh &mesh) -> int32_t {
    constexpr bool is3D = std::same_as<Mesh, MeshPrimitive3D>;
    if (attribute == 3 && !is3D) return 0;
    const size_t first = static_cast<size_t>(start);
    const size_t wanted = static_cast<size_t>(capacity / width);
    const size_t n = first < mesh.vertexCount() ? std::min(wanted, mesh.vertexCount() - first) : 0;
    for (size_t i = 0; i < n; ++i) {
      const auto &vertex = *mesh.vertex(first + i);
      float *o = out + i * width;
      switch (attribute) {
      case 0: o[0] = vertex.position.x, o[1] = vertex.position.y, o[2] = vertex.position.z; break;
      case 1: o[0] = vertex.texCoord.x, o[1] = vertex.texCoord.y; break;
      case 2:
        o[0] = vertex.color.r(), o[1] = vertex.color.g(), o[2] = vertex.color.b(), o[3] = vertex.color.a();
        break;
      default:
        if constexpr (is3D) o[0] = vertex.normal.x, o[1] = vertex.normal.y, o[2] = vertex.normal.z;
        break;
      }
    }
    return static_cast<int32_t>(n) * width;
  });
}

int32_t Dnh_Primitive_SetIndices(const int32_t handle, const int32_t *indices, const int32_t count) {
  return withMesh(handle, [&](auto &mesh) -> int32_t {
    if (!indices || count <= 0) {
      mesh.sequentialIndices();
      return 1;
    }
    Vec<u16> list(static_cast<size_t>(count));
    for (size_t i = 0; i < list.size(); ++i) {
      if (indices[i] < 0 || static_cast<size_t>(indices[i]) >= mesh.vertexCount()) return 0;
      list[i] = static_cast<u16>(indices[i]);
    }
    mesh.indices(list);
    return 1;
  });
}

int32_t Dnh_Primitive_GetIndexCount(const int32_t handle) {
  return withMesh(handle, [](auto &mesh) -> int32_t { return static_cast<int32_t>(mesh.indices().size()); });
}

int32_t Dnh_Primitive_GetIndices(const int32_t handle, int32_t *out, const int32_t capacity) {
  if (!out || capacity <= 0) return 0;
  return withMesh(handle, [&](auto &mesh) -> int32_t {
    const Vec<u16> &list = mesh.indices();
    const size_t n = std::min(list.size(), static_cast<size_t>(capacity));
    for (size_t i = 0; i < n; ++i) out[i] = list[i];
    return static_cast<int32_t>(n);
  });
}

//****************************************************************************
// Tier 3: SpriteList2D
//****************************************************************************
int32_t Dnh_SpriteList2D_Create() {
  auto obj = std::make_shared<script::SpriteListObject2D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_SpriteList2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_SpriteList2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_SpriteList2D_SetDestCenter(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationCenter();
  }
}

void Dnh_SpriteList2D_AddVertex(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->AddVertex();
}

void Dnh_SpriteList2D_CloseVertex(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->CloseVertex();
}

void Dnh_SpriteList2D_SetAutoClearVertexCount(const int32_t handle, const int32_t enable) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *list = obj->GetSpritePointer()) list->autoClearVertex(enable != 0);
  }
}

void Dnh_SpriteList2D_ClearVertexCount(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->ClearVertexCount();
}

//****************************************************************************
// Tier 3: ParticleList2D/3D
//****************************************************************************
int32_t Dnh_ParticleList2D_Create() {
  auto obj = std::make_shared<script::ParticleListObject2D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

int32_t Dnh_ParticleList3D_Create() {
  auto obj = std::make_shared<script::ParticleListObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_ParticleList_SetSourceRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const rect r{x, y, w, h};
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  }
}

void Dnh_ParticleList_SetDestRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const rect r{x, y, w, h};
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  }
}

void Dnh_ParticleList_ClearInstance(const int32_t handle, const int32_t is3D) {
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->clearInstances();
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->clearInstances();
    }
  }
}

void Dnh_ParticleList_AddInstance(
  const int32_t handle, const int32_t is3D, const int32_t r, const int32_t g, const int32_t b, const int32_t a,
  const float x, const float y, const float z, const float extraX, const float sx, const float sy, const float sz,
  const float extraY, const float ax, const float ay, const float az, const float extraZ
) {
  const InstanceData instance{
    .color = u8color4(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b), static_cast<u8>(a)),
    .posEx = vec4(x, y, z, extraX),
    .scaleEx = vec4(sx, sy, sz, extraY),
    .angleEx = vec4(ax, ay, az, extraZ),
  };

  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  }
}

//****************************************************************************
// Tier 3: Trajectory3D
//****************************************************************************
int32_t Dnh_Trajectory3D_Create() {
  auto obj = std::make_shared<script::TrajectoryObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Trajectory3D_SetInitialLine(
  const int32_t handle, const float x1, const float y1, const float z1, const float x2, const float y2,
  const float z2
) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) {
    obj->SetInitialLine(vec3(x1, y1, z1), vec3(x2, y2, z2));
  }
}

int32_t Dnh_Trajectory3D_GetPointCount(const int32_t handle) {
  script::TrajectoryObject3D *obj = getTrajectory3D(handle);
  return obj ? static_cast<int32_t>(obj->GetPointCount()) : 0;
}

void Dnh_Trajectory3D_SetAlphaVariation(const int32_t handle, const float variation) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetAlphaVariation(variation);
}

void Dnh_Trajectory3D_SetComplementCount(const int32_t handle, const int32_t count) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetComplementCount(count);
}

void Dnh_Primitive_SetVertexUVT(const int32_t handle, const int32_t index, const float u, const float v) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj) return;

  const Rc<Texture> texture = obj->GetTexture();
  const float w = texture ? static_cast<float>(texture->width()) : 1.f;
  const float h = texture ? static_cast<float>(texture->height()) : 1.f;
  obj->SetVertexUV(static_cast<size_t>(index), u / std::max(w, 1.f), v / std::max(h, 1.f));
}
