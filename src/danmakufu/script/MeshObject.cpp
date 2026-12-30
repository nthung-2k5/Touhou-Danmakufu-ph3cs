#include "danmakufu/script/MeshObject.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Mesh.hpp"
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
// MeshObject
//****************************************************************************
MeshObject::MeshObject() {
  typeObject_ = TypeObject::Mesh;
  bZWrite_ = true;
  bZTest_ = true;
  bFogEnable_ = true;
  time_ = 0;
  anime_ = "";
  color_ = 0xffffffff;
  bCoordinate2D_ = false;
}

void MeshObject::Clone(ObjectBase *_src) {
  DrawableObject::Clone(_src);

  auto src = (MeshObject *)_src;

  // Mesh is an immutable, shared cached asset (like Texture/Program) - SetMesh() rebuilds this
  // object's own private per-instance MeshPrimitive3D copies from it (see graphics/Mesh.hpp).
  SetMesh(src->mesh_);
  shader_ = src->shader_;

  time_ = src->time_;
  anime_ = src->anime_;
  bCoordinate2D_ = src->bCoordinate2D_;
}

void MeshObject::SetMesh(Rc<Mesh> mesh) {
  mesh_ = MOVE(mesh);
  instances_.clear();
  if (!mesh_) return;

  instances_.reserve(mesh_->buckets().size());
  for (const MeshBucket &bucket : mesh_->buckets()) {
    auto renderMesh = std::make_unique<MeshPrimitive3D>();
    renderMesh->setParentReference(this);

    renderMesh->vertexCount(bucket.vertices.size());
    for (size_t i = 0; i < bucket.vertices.size(); ++i) {
      if (Vertex3D *vert = renderMesh->vertex(i)) *vert = bucket.vertices[i];
    }
    renderMesh->indices(bucket.indices);

    instances_.push_back(MeshInstance{MOVE(renderMesh), bucket.texture});
  }
}

// No render pass may open outside FrameRenderer::render() (see DrawableObject::Render's
// own comment) - every owned instance is synced then enqueued here, mirroring the base class's
// single-object path since this class doesn't use mRenderObject.
void MeshObject::Render() {
  if (instances_.empty()) return;

  SetRenderState();

  for (MeshInstance &inst : instances_) {
    if (!inst.renderMesh) continue;
    inst.renderMesh->visible = bVisible_;
    inst.renderMesh->layer = layer_;
    inst.renderMesh->subLayer = subLayer_;
    inst.renderMesh->drawKey = drawKey_;
    engine().frameRenderer().layers().enqueue(*inst.renderMesh);
  }
}

void MeshObject::SetRenderState() {
  if (auto relative = objRelative_.lock()) {
    relative->SetRenderState();
    if (!relativeMatrixCache_) relativeMatrixCache_ = std::make_shared<mat4>();
    *relativeMatrixCache_ = relative->GetCurrentTransformMatrix().value_or(mat4(1.0f));
  } else {
    relativeMatrixCache_ = nullptr;
  }

  const u8color4 color = ColorMath::ARGBToColor(color_);
  const CullMode cull = modeCulling_;
  const TextureFilter minFilter = filterMin_;
  const TextureFilter magFilter = filterMag_;
  const TextureFilter mipFilter = filterMip_;

  for (MeshInstance &inst : instances_) {
    if (!inst.renderMesh) continue;
    MeshPrimitive3D &obj = *inst.renderMesh;

    obj.transform.position = vec3(position_.x, position_.y, position_.z);
    obj.transform.angle = vec3(angle_.x, angle_.y, angle_.z);
    obj.transform.scale = vec3(scale_.x, scale_.y, scale_.z);
    obj.transform.relativeMatrix = relativeMatrixCache_;
    obj.transform.disableMatrixTransform = !bEnableMatrix_;
    obj.useScreenCamera = bCoordinate2D_;

    obj.color = color;
    obj.material.texture = inst.texture;
    obj.material.shader = shader_;
    obj.blendMode = typeBlend_;
    obj.cullMode = cull;
    obj.depthTest = bZTest_;
    obj.depthWrite = bZWrite_;
    obj.invertRGB = (typeBlend_ == BlendMode::ALPHA_INV);
    obj.minFilter = minFilter;
    obj.magFilter = magFilter;
    obj.mipFilter = mipFilter;
  }
}

void MeshObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<ArgbColor>(std::clamp(g, 0, 255)) << 8) | static_cast<ArgbColor>(std::clamp(b, 0, 255));
}

void MeshObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(std::clamp(alpha, 0, 255)) << 24);
}
