#include <algorithm>
#include <cassert>

#include "Objects/DxObject.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "Graphics/Graphics.hpp"
#include "Graphics/Mesh.hpp"
#include "Input/ReplayInputManager.hpp"
#include "Objects/DxUtility.hpp"
#include "Utility/System.hpp"
#include "Engine.hpp"

using namespace danmakufu;

//****************************************************************************
// DxScriptObjectBase
//****************************************************************************
DxScriptObjectBase::DxScriptObjectBase() {
  manager_ = nullptr;

  idObject_ = ID_INVALID;
  typeObject_ = TypeObject::Base;

  bDelete_ = false;
  bActive_ = false;
  bVisible_ = true;
  layer_ = RenderLayer::World;
  subLayer_ = 50; // the original default render priority, 0.5

  frameExist_ = 0;
}

DxScriptObjectBase::~DxScriptObjectBase() {
  // if (manager_ != nullptr && idObject_ != ID_INVALID)
  //	manager_->listUnusedIndex_.push_back(idObject_);
}

void DxScriptObjectBase::Clone(DxScriptObjectBase *src) {
  bActive_ = src->bActive_;
  bVisible_ = src->bVisible_;
  layer_ = src->layer_;
  subLayer_ = src->subLayer_;
  frameExist_ = src->frameExist_;
}

//****************************************************************************
// Color/state conversion helpers - the script-facing API is still D3D9-shaped
// (D3DCOLOR, D3DCULL, D3DTEXTUREFILTERTYPE); these translate it into the OpenGL
// renderer's own types (Graphics/RenderObject.hpp, Graphics/RenderState.hpp).
//****************************************************************************
namespace {
u8color4 ToU8Color(D3DCOLOR c) {
  return u8color4(
    static_cast<u8>((c >> 16) & 0xff),
    static_cast<u8>((c >> 8) & 0xff),
    static_cast<u8>(c & 0xff),
    static_cast<u8>((c >> 24) & 0xff)
  );
}

D3DCOLOR FromU8Color(u8color4 c) {
  return (static_cast<D3DCOLOR>(c.a()) << 24) | (static_cast<D3DCOLOR>(c.r()) << 16) |
         (static_cast<D3DCOLOR>(c.g()) << 8) | static_cast<D3DCOLOR>(c.b());
}

CullMode ToCullMode(D3DCULL c) {
  switch (c) {
  case D3DCULL_CW:
    return CullMode::CLOCKWISE;
  case D3DCULL_CCW:
    return CullMode::COUNTER_CLOCKWISE;
  default:
    return CullMode::NONE;
  }
}

TextureFilter ToTextureFilter(D3DTEXTUREFILTERTYPE f) {
  switch (f) {
  case D3DTEXF_POINT:
    return TextureFilter::Point;
  case D3DTEXF_LINEAR:
    return TextureFilter::Linear;
  case D3DTEXF_ANISOTROPIC:
    return TextureFilter::Anisotropic;
  default:
    return TextureFilter::None;
  }
}
} // namespace

//****************************************************************************
// DxScriptRenderObject
//****************************************************************************
DxScriptRenderObject::DxScriptRenderObject() {
  bZWrite_ = false;
  bZTest_ = false;
  bFogEnable_ = false;
  typeBlend_ = BlendMode::ALPHA;
  modeCulling_ = D3DCULL_NONE;
  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);

  color_ = 0xffffffff;

  filterMin_ = D3DTEXF_LINEAR;
  filterMag_ = D3DTEXF_LINEAR;
  filterMip_ = D3DTEXF_NONE;
  bVertexShaderMode_ = false;
  bEnableMatrix_ = true;
}

void DxScriptRenderObject::Clone(DxScriptObjectBase *_src) {
  DxScriptObjectBase::Clone(_src);

  auto src = (DxScriptRenderObject *)_src;

  bZWrite_ = src->bZWrite_;
  bZTest_ = src->bZTest_;
  bFogEnable_ = src->bFogEnable_;
  modeCulling_ = src->modeCulling_;

  position_ = src->position_;
  angle_ = src->angle_;
  scale_ = src->scale_;
  typeBlend_ = src->typeBlend_;
  color_ = src->color_;

  filterMin_ = src->filterMin_;
  filterMag_ = src->filterMag_;
  filterMip_ = src->filterMip_;
  bVertexShaderMode_ = src->bVertexShaderMode_;
  bEnableMatrix_ = src->bEnableMatrix_;

  objRelative_ = src->objRelative_;

  if (mRenderObject && src->mRenderObject) mRenderObject->copy(src->mRenderObject.get());
}

// Syncs the D3D9-shaped state above into mRenderObject. Also the point where a relative
// object's transform is resolved into a fresh world matrix each frame - relativeMatrixCache_
// holds the VALUE (not a live reference) so Transform::toMatrix() can multiply against it
// safely even after the parent has moved on to its own next frame's state.
void DxScriptRenderObject::SetRenderState() {
  if (!mRenderObject) return;

  if (auto relative = objRelative_.lock()) {
    relative->SetRenderState();
    if (!relativeMatrixCache_) relativeMatrixCache_ = std::make_shared<mat4>();
    *relativeMatrixCache_ = relative->GetCurrentTransformMatrix().value_or(mat4(1.0f));
    mRenderObject->transform.relativeMatrix = relativeMatrixCache_;
  } else {
    mRenderObject->transform.relativeMatrix = nullptr;
  }

  mRenderObject->transform.position = vec3(position_.x, position_.y, position_.z);
  mRenderObject->transform.angle = vec3(angle_.x, angle_.y, angle_.z);
  mRenderObject->transform.scale = vec3(scale_.x, scale_.y, scale_.z);
  mRenderObject->transform.disableMatrixTransform = !bEnableMatrix_;

  mRenderObject->color = ToU8Color(color_);
  mRenderObject->blendMode = typeBlend_;
  mRenderObject->cullMode = ToCullMode(modeCulling_);
  mRenderObject->depthTest = bZTest_;
  mRenderObject->depthWrite = bZWrite_;
  mRenderObject->invertRGB = (typeBlend_ == BlendMode::ALPHA_INV);
  mRenderObject->minFilter = ToTextureFilter(filterMin_);
  mRenderObject->magFilter = ToTextureFilter(filterMag_);
  mRenderObject->mipFilter = ToTextureFilter(filterMip_);
}

// The legacy immediate-mode draw call is now a collect-pass enqueue: FrameRenderer::render()
// is the only place a render pass may open (see Graphics/FrameRenderer.cpp), so this must run
// while the frame's objects are collected, before MainWindow::loop() acquires the command buffer.
void DxScriptRenderObject::Render() {
  if (!mRenderObject) return;
  SetRenderState();
  // What the script set with Obj_SetVisible: a hidden object is not drawn to the screen (a render-to-texture pass that names
  // it draws it all the same, see FrameRenderer::runTexturePasses)
  mRenderObject->visible = bVisible_;
  mRenderObject->layer = layer_;
  mRenderObject->subLayer = subLayer_;
  mRenderObject->drawKey = drawKey_;
  engine().frameRenderer().layers().enqueue(*mRenderObject);
}

//****************************************************************************
// DxScriptShaderObject
//****************************************************************************
DxScriptShaderObject::DxScriptShaderObject() { typeObject_ = TypeObject::Shader; }

void DxScriptShaderObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptShaderObject *)_src;

  // Program is an immutable compiled asset (Graphics/Shader.hpp) - sharing the reference is
  // equivalent to the old deep-copy-by-source-data behavior, without a data-copy API to call.
  shader_ = src->shader_;
}

//****************************************************************************
// DxScriptPrimitiveObject
//****************************************************************************
DxScriptPrimitiveObject::DxScriptPrimitiveObject() {
  angX_ = vec2(1, 0);
  angY_ = vec2(1, 0);
  angZ_ = vec2(1, 0);
}

void DxScriptPrimitiveObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptPrimitiveObject *)_src;

  angX_ = src->angX_;
  angY_ = src->angY_;
  angZ_ = src->angZ_;
}

void DxScriptPrimitiveObject::SetAngleX(float x) {
  x = static_cast<float>(Math::DegreeToRadian(x));
  if (angle_.x != x) {
    angle_.x = x;
    angX_ = vec2(cosf(-x), sinf(-x));
  }
}

void DxScriptPrimitiveObject::SetAngleY(float y) {
  y = static_cast<float>(Math::DegreeToRadian(y));
  if (angle_.y != y) {
    angle_.y = y;
    angY_ = vec2(cosf(-y), sinf(-y));
  }
}

void DxScriptPrimitiveObject::SetAngleZ(float z) {
  z = static_cast<float>(Math::DegreeToRadian(z));
  if (angle_.z != z) {
    angle_.z = z;
    angZ_ = vec2(cosf(-z), sinf(-z));
  }
}

//****************************************************************************
// DxScriptPrimitiveObject2D
//****************************************************************************
DxScriptPrimitiveObject2D::DxScriptPrimitiveObject2D() {
  typeObject_ = TypeObject::Primitive2D;
  mRenderObject = std::make_unique<MeshPrimitive2D>();
  mRenderObject->setParentReference(this);

  bZWrite_ = false;
  bZTest_ = false;
}

// D3DPT_POINTLIST/D3DPT_TRIANGLEFAN have no PrimitiveType equivalent (both removed from the
// enum, RenderState.hpp - triangle fans have no SDL GPU primitive topology, and nothing ever
// used point lists) - a script that still passes either constant falls through to the same
// TriangleList default as any other unrecognized value, matching the pre-existing fallback
// behavior for out-of-range input rather than silently misinterpreting one topology as another.
void DxScriptPrimitiveObject2D::SetPrimitiveType(D3DPRIMITIVETYPE type) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  switch (type) {
  case D3DPT_LINELIST:
    obj->primitiveType(PrimitiveType::LineList);
    break;
  case D3DPT_LINESTRIP:
    obj->primitiveType(PrimitiveType::LineStrip);
    break;
  case D3DPT_TRIANGLESTRIP:
    obj->primitiveType(PrimitiveType::TriangleStrip);
    break;
  default:
    obj->primitiveType(PrimitiveType::TriangleList);
    break;
  }
}

D3DPRIMITIVETYPE DxScriptPrimitiveObject2D::GetPrimitiveType() {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return D3DPT_TRIANGLELIST;
  switch (obj->primitiveType()) {
  case PrimitiveType::LineList:
    return D3DPT_LINELIST;
  case PrimitiveType::LineStrip:
    return D3DPT_LINESTRIP;
  case PrimitiveType::TriangleStrip:
    return D3DPT_TRIANGLESTRIP;
  default:
    return D3DPT_TRIANGLELIST;
  }
}

void DxScriptPrimitiveObject2D::SetVertexCount(size_t count) {
  if (MeshPrimitive2D *obj = GetRenderObject()) obj->vertexCount(count);
}

size_t DxScriptPrimitiveObject2D::GetVertexCount() {
  MeshPrimitive2D *obj = GetRenderObject();
  return obj ? obj->vertexCount() : 0;
}

void DxScriptPrimitiveObject2D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<D3DCOLOR>(std::clamp(g, 0, 255)) << 8) | static_cast<D3DCOLOR>(std::clamp(b, 0, 255));
}

void DxScriptPrimitiveObject2D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(std::clamp(alpha, 0, 255)) << 24);
}

bool DxScriptPrimitiveObject2D::IsValidVertexIndex(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  return obj && index < obj->vertexCount();
}

void DxScriptPrimitiveObject2D::SetVertexPosition(size_t index, float x, float y, float z) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->position = vec3(x, y, z);
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject2D::SetVertexUV(size_t index, float u, float v) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->texCoord = vec2(u, v);
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject2D::SetVertexAlpha(size_t index, int alpha) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->color.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject2D::SetVertexColor(size_t index, int r, int g, int b) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex2D *vert = obj->vertex(index)) {
    vert->color.r() = static_cast<u8>(std::clamp(r, 0, 255));
    vert->color.g() = static_cast<u8>(std::clamp(g, 0, 255));
    vert->color.b() = static_cast<u8>(std::clamp(b, 0, 255));
    obj->markDirty();
  }
}

D3DCOLOR DxScriptPrimitiveObject2D::GetVertexColor(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return 0xffffffff;
  Vertex2D *vert = obj->vertex(index);
  return vert ? FromU8Color(vert->color) : 0xffffffff;
}

vec3 DxScriptPrimitiveObject2D::GetVertexPosition(size_t index) {
  MeshPrimitive2D *obj = GetRenderObject();
  if (!obj) return vec3(0, 0, 0);
  Vertex2D *vert = obj->vertex(index);
  if (!vert) return vec3(0, 0, 0);
  return vec3(vert->position.x, vert->position.y, vert->position.z);
}

void DxScriptPrimitiveObject2D::SetPermitCamera(bool bPermit) {
  // No per-object camera toggle in the OpenGL renderer - RenderContext::camera2D is applied
  // uniformly to every Vertex2D-format draw within a layer (Graphics/RenderObject.hpp).
  // Documented no-op; breaking change accepted per the M2 plan.
}

//****************************************************************************
// DxScriptSpriteObject2D
//****************************************************************************
DxScriptSpriteObject2D::DxScriptSpriteObject2D() {
  typeObject_ = TypeObject::Sprite2D;
  mRenderObject = std::make_unique<Sprite2D>();
  mRenderObject->setParentReference(this);
}

//****************************************************************************
// DxScriptSpriteListObject2D
//****************************************************************************
DxScriptSpriteListObject2D::DxScriptSpriteListObject2D() {
  typeObject_ = TypeObject::SpriteList2D;
  mRenderObject = std::make_unique<SpriteList2D>();
  mRenderObject->setParentReference(this);
}

void DxScriptSpriteListObject2D::SetRenderState() {
  DxScriptPrimitiveObject2D::SetRenderState();

  if (SpriteList2D *obj = GetSpritePointer()) {
    obj->transform.position = vec3{0.f};
    obj->transform.angle = vec3{0.f};
    obj->transform.scale = vec3{1.f};
    obj->color = u8color4{255, 255, 255, 255};
  }
}

void DxScriptSpriteListObject2D::CleanUp() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->clear();
}

void DxScriptSpriteListObject2D::SetColor(int r, int g, int b) {
  SpriteList2D *obj = GetSpritePointer();
  if (!obj) return;
  u8color4 c(
    static_cast<u8>(std::clamp(r, 0, 255)),
    static_cast<u8>(std::clamp(g, 0, 255)),
    static_cast<u8>(std::clamp(b, 0, 255)),
    static_cast<u8>((color_ >> 24) & 0xff)
  );
  color_ = FromU8Color(c);
  obj->spriteColor(c);
}

void DxScriptSpriteListObject2D::SetAlpha(int alpha) {
  SpriteList2D *obj = GetSpritePointer();
  if (!obj) return;
  u8color4 c = ToU8Color(color_);
  c.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
  color_ = FromU8Color(c);
  obj->spriteColor(c);
}

void DxScriptSpriteListObject2D::AddVertex() {
  // SpriteList2D::addSprite only supports a Z-axis rotation per sprite, unlike the old
  // angX_/angY_/angZ_ interpolated-triple-angle scheme - breaking change accepted per plan.
  if (SpriteList2D *obj = GetSpritePointer())
    obj->addSprite(vec3(position_.x, position_.y, position_.z), angle_.z, vec3(scale_.x, scale_.y, scale_.z));
}

void DxScriptSpriteListObject2D::CloseVertex() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->closeVertex();

  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);
}

void DxScriptSpriteListObject2D::ClearVertexCount() {
  if (SpriteList2D *obj = GetSpritePointer()) obj->clear();

  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);
}

//****************************************************************************
// DxScriptPrimitiveObject3D
//****************************************************************************
DxScriptPrimitiveObject3D::DxScriptPrimitiveObject3D() {
  typeObject_ = TypeObject::Primitive3D;
  mRenderObject = std::make_unique<MeshPrimitive3D>();
  mRenderObject->setParentReference(this);
  bZWrite_ = false;
  bZTest_ = true;
  bFogEnable_ = true;
}

void DxScriptPrimitiveObject3D::SetRenderState() {
  // The old D3D9 code refreshed a per-frame objRender_->SetRelativeMatrix(mesh->
  // GetAnimationMatrix(...)) here so a relative object could track an attachment point on an
  // animated mesh. Mesh (Graphics/Mesh.hpp) has no bones/animation - it's static
  // Assimp-imported geometry - so there is no animation matrix to refresh. A relative
  // DxScriptMeshObject still composes correctly via the base class's generic
  // Transform::relativeMatrix handling below, just against the mesh's plain
  // position/angle/scale rather than any per-bone transform.
  DxScriptRenderObject::SetRenderState();
}

// D3DPT_POINTLIST/D3DPT_TRIANGLEFAN have no PrimitiveType equivalent - see the identical note
// on DxScriptPrimitiveObject2D::SetPrimitiveType above.
void DxScriptPrimitiveObject3D::SetPrimitiveType(D3DPRIMITIVETYPE type) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  switch (type) {
  case D3DPT_LINELIST:
    obj->primitiveType(PrimitiveType::LineList);
    break;
  case D3DPT_LINESTRIP:
    obj->primitiveType(PrimitiveType::LineStrip);
    break;
  case D3DPT_TRIANGLESTRIP:
    obj->primitiveType(PrimitiveType::TriangleStrip);
    break;
  default:
    obj->primitiveType(PrimitiveType::TriangleList);
    break;
  }
}

D3DPRIMITIVETYPE DxScriptPrimitiveObject3D::GetPrimitiveType() {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return D3DPT_TRIANGLELIST;
  switch (obj->primitiveType()) {
  case PrimitiveType::LineList:
    return D3DPT_LINELIST;
  case PrimitiveType::LineStrip:
    return D3DPT_LINESTRIP;
  case PrimitiveType::TriangleStrip:
    return D3DPT_TRIANGLESTRIP;
  default:
    return D3DPT_TRIANGLELIST;
  }
}

void DxScriptPrimitiveObject3D::SetVertexCount(size_t count) {
  if (MeshPrimitive3D *obj = GetRenderObject()) obj->vertexCount(count);
}

size_t DxScriptPrimitiveObject3D::GetVertexCount() {
  MeshPrimitive3D *obj = GetRenderObject();
  return obj ? obj->vertexCount() : 0;
}

void DxScriptPrimitiveObject3D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<D3DCOLOR>(std::clamp(g, 0, 255)) << 8) | static_cast<D3DCOLOR>(std::clamp(b, 0, 255));
}

void DxScriptPrimitiveObject3D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(std::clamp(alpha, 0, 255)) << 24);
}

bool DxScriptPrimitiveObject3D::IsValidVertexIndex(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  return obj && index < obj->vertexCount();
}

void DxScriptPrimitiveObject3D::SetVertexPosition(size_t index, float x, float y, float z) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->position = vec3(x, y, z);
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject3D::SetVertexUV(size_t index, float u, float v) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->texCoord = vec2(u, v);
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject3D::SetVertexAlpha(size_t index, int alpha) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->color.a() = static_cast<u8>(std::clamp(alpha, 0, 255));
    obj->markDirty();
  }
}

void DxScriptPrimitiveObject3D::SetVertexColor(size_t index, int r, int g, int b) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return;
  if (Vertex3D *vert = obj->vertex(index)) {
    vert->color.r() = static_cast<u8>(std::clamp(r, 0, 255));
    vert->color.g() = static_cast<u8>(std::clamp(g, 0, 255));
    vert->color.b() = static_cast<u8>(std::clamp(b, 0, 255));
    obj->markDirty();
  }
}

D3DCOLOR DxScriptPrimitiveObject3D::GetVertexColor(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return 0xffffffff;
  Vertex3D *vert = obj->vertex(index);
  return vert ? FromU8Color(vert->color) : 0xffffffff;
}

vec3 DxScriptPrimitiveObject3D::GetVertexPosition(size_t index) {
  MeshPrimitive3D *obj = GetRenderObject();
  if (!obj) return vec3(0, 0, 0);
  Vertex3D *vert = obj->vertex(index);
  if (!vert) return vec3(0, 0, 0);
  return vec3(vert->position.x, vert->position.y, vert->position.z);
}

//****************************************************************************
// DxScriptSpriteObject3D
//****************************************************************************
DxScriptSpriteObject3D::DxScriptSpriteObject3D() {
  typeObject_ = TypeObject::Sprite3D;
  mRenderObject = std::make_unique<Sprite3D>();
  mRenderObject->setParentReference(this);
}

//****************************************************************************
// DxScriptTrajectoryObject3D
//****************************************************************************
DxScriptTrajectoryObject3D::DxScriptTrajectoryObject3D() {
  typeObject_ = TypeObject::Trajectory3D;
  mRenderObject = std::make_unique<MeshPrimitive3D>();
  mRenderObject->setParentReference(this);
  if (MeshPrimitive3D *obj = GetRenderObject()) obj->primitiveType(PrimitiveType::LineStrip);
  color_ = 0xffffffff;
}

void DxScriptTrajectoryObject3D::Work() {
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

void DxScriptTrajectoryObject3D::SetRenderState() {
  if (!mRenderObject) return;

  // See class comment: points_ already holds absolute world-space positions, so the generic
  // position_/angle_/scale_/relativeMatrix sync (DxScriptRenderObject::SetRenderState()) must
  // NOT run here - it would displace the whole trail by this object's own transform on top of
  // what's already baked into the vertices.
  mRenderObject->transform = Transform{};

  mRenderObject->color = ToU8Color(color_);
  mRenderObject->blendMode = typeBlend_;
  mRenderObject->cullMode = ToCullMode(modeCulling_);
  mRenderObject->depthTest = bZTest_;
  mRenderObject->depthWrite = bZWrite_;
  mRenderObject->invertRGB = (typeBlend_ == BlendMode::ALPHA_INV);
  mRenderObject->minFilter = ToTextureFilter(filterMin_);
  mRenderObject->magFilter = ToTextureFilter(filterMag_);
  mRenderObject->mipFilter = ToTextureFilter(filterMip_);
}

void DxScriptTrajectoryObject3D::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<D3DCOLOR>(std::clamp(g, 0, 255)) << 8) | static_cast<D3DCOLOR>(std::clamp(b, 0, 255));
}

void DxScriptTrajectoryObject3D::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(std::clamp(alpha, 0, 255)) << 24);
}

void DxScriptTrajectoryObject3D::SetInitialLine(const vec3 &pos1, const vec3 &pos2) {
  points_.clear();
  points_.emplace_back(pos1.x, pos1.y, pos1.z);
  points_.emplace_back(pos2.x, pos2.y, pos2.z);
  rebuildMesh();
}

void DxScriptTrajectoryObject3D::SetAlphaVariation(const float variation) {
  alphaVariation_ = std::clamp(variation, 0.0f, 1.0f);
  rebuildMesh();
}

void DxScriptTrajectoryObject3D::SetComplementCount(const int count) {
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
void DxScriptTrajectoryObject3D::rebuildMesh() {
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
// DxScriptParticleListObject2D
//****************************************************************************
DxScriptParticleListObject2D::DxScriptParticleListObject2D() {
  typeObject_ = TypeObject::ParticleList2D;
  mRenderObject = std::make_unique<ParticleList2D>();
  mRenderObject->setParentReference(this);
}

void DxScriptParticleListObject2D::CleanUp() {
  if (ParticleList2D *obj = GetParticlePointer()) obj->clearInstances();
}

//****************************************************************************
// DxScriptParticleListObject3D
//****************************************************************************
DxScriptParticleListObject3D::DxScriptParticleListObject3D() {
  typeObject_ = TypeObject::ParticleList3D;
  mRenderObject = std::make_unique<ParticleList3D>();
  mRenderObject->setParentReference(this);
}

void DxScriptParticleListObject3D::CleanUp() {
  if (ParticleList3D *obj = GetParticlePointer()) obj->clearInstances();
}

//****************************************************************************
// DxScriptMeshObject
//****************************************************************************
DxScriptMeshObject::DxScriptMeshObject() {
  typeObject_ = TypeObject::Mesh;
  bZWrite_ = true;
  bZTest_ = true;
  bFogEnable_ = true;
  time_ = 0;
  anime_ = "";
  color_ = 0xffffffff;
  bCoordinate2D_ = false;
}

void DxScriptMeshObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptMeshObject *)_src;

  // Mesh is an immutable, shared cached asset (like Texture/Program) - SetMesh() rebuilds this
  // object's own private per-instance MeshPrimitive3D copies from it (see Graphics/Mesh.hpp).
  SetMesh(src->mesh_);
  shader_ = src->shader_;

  time_ = src->time_;
  anime_ = src->anime_;
  bCoordinate2D_ = src->bCoordinate2D_;
}

void DxScriptMeshObject::SetMesh(Rc<Mesh> mesh) {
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

// No render pass may open outside FrameRenderer::render() (see DxScriptRenderObject::Render's
// own comment) - every owned instance is synced then enqueued here, mirroring the base class's
// single-object path since this class doesn't use mRenderObject.
void DxScriptMeshObject::Render() {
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

void DxScriptMeshObject::SetRenderState() {
  if (auto relative = objRelative_.lock()) {
    relative->SetRenderState();
    if (!relativeMatrixCache_) relativeMatrixCache_ = std::make_shared<mat4>();
    *relativeMatrixCache_ = relative->GetCurrentTransformMatrix().value_or(mat4(1.0f));
  } else {
    relativeMatrixCache_ = nullptr;
  }

  const u8color4 color = ToU8Color(color_);
  const CullMode cull = ToCullMode(modeCulling_);
  const TextureFilter minFilter = ToTextureFilter(filterMin_);
  const TextureFilter magFilter = ToTextureFilter(filterMag_);
  const TextureFilter mipFilter = ToTextureFilter(filterMip_);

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

void DxScriptMeshObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<D3DCOLOR>(std::clamp(g, 0, 255)) << 8) | static_cast<D3DCOLOR>(std::clamp(b, 0, 255));
}

void DxScriptMeshObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(std::clamp(alpha, 0, 255)) << 24);
}

//****************************************************************************
// DxScriptTextObject
//****************************************************************************
DxScriptTextObject::DxScriptTextObject() {
  typeObject_ = TypeObject::Text;
  change_ = CHANGE_ALL;
  bAutoCenter_ = true;
  center_ = vec2(0.f);

  // Like the original, script text is MS Gothic unless a font is asked for (the engine default, Meiryo, is much wider).
  static const bool hasFace = [] { return System::getSystemFontFilePath("MS Gothic").has_value(); }();
  if (hasFace) text_.fontFace("MS Gothic");
}

void DxScriptTextObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptTextObject *)_src;

  change_ = CHANGE_ALL;

  text_.Copy(src->text_);

  textInfo_ = {};
  objRender_ = nullptr;
  _UpdateRenderer();

  center_ = src->center_;
  bAutoCenter_ = src->bAutoCenter_;
}

// Bypasses the base class's generic mRenderObject-based Render() entirely (mRenderObject stays
// null for this class) - Text's own TextRenderObject already holds one Sprite2D per glyph, so
// this just syncs the group transform/color from the usual D3D9-shaped fields and enqueues.
void DxScriptTextObject::Render() {
  if (!bVisible_) return; // (the other render objects check this through RenderObject::visible)
  text_.position(ivec2(static_cast<int>(position_.x), static_cast<int>(position_.y)));
  _UpdateRenderer();
  if (!objRender_) return;

  objRender_->position(vec2(position_.x, position_.y));
  objRender_->angle(vec3(angle_.x, angle_.y, angle_.z));
  objRender_->scale(vec3(scale_.x / supersample_, scale_.y / supersample_, scale_.z));
  objRender_->vertexColor(DxMath::ARGBToColor(color_));
  objRender_->blendMode(typeBlend_);
  objRender_->transCenter(center_ * supersample_);
  objRender_->autoCenter(bAutoCenter_);

  objRender_->enqueue(layer_, subLayer_, drawKey_);
}

// MS Gothic ships embedded bitmap strikes for small sizes, and FreeType then uses them instead of the outline: no bold, no
// border, the wrong width. Small text is therefore laid out and rasterised at MIN_OUTLINE_SIZE and drawn scaled down.
namespace {
constexpr float MIN_OUTLINE_SIZE = 24.f;
constexpr float BORDER_FEEL = 0.75f;
}

void DxScriptTextObject::_BuildInfo(const bool buildRenderer) {
  const float size = static_cast<float>(text_.fontSize());
  // (a whole factor: scaling down by exactly 1/2 averages whole pixels, any other ratio blurs the outline thicker)
  supersample_ = size > 0.f && size < MIN_OUTLINE_SIZE ? std::ceil(MIN_OUTLINE_SIZE / size) : 1.f;
  const float f = supersample_;

  if (f == 1.f) {
    textInfo_ = text_.createTextInfo();
    return;
  }

  // Everything measured in pixels is scaled by f while the info is built, then put back
  const auto borderWidth = text_.font().borderWidth;
  const auto maxWidth = text_.maxWidth();
  const auto maxHeight = text_.maxHeight();
  const auto linePitch = text_.linePitch();
  const auto sidePitch = text_.sidePitch();
  const auto margin = text_.margin();

  text_.fontSize(size * f);
  // (the original's border fades out over its width, so it reads thinner than SDL_ttf's solid stroke of the same width)
  text_.fontBorderWidth(static_cast<int>(std::round(static_cast<float>(borderWidth) * f * BORDER_FEEL)));
  text_.maxWidth(static_cast<int>(static_cast<float>(maxWidth) * f));
  text_.maxHeight(static_cast<int>(static_cast<float>(maxHeight) * f));
  text_.linePitch(linePitch * f);
  text_.sidePitch(sidePitch * f);
  text_.margin(irect{margin.position * static_cast<int>(f), margin.size * static_cast<int>(f)});
  text_.markupScale(f); // (markup sizes and offsets too)

  textInfo_ = text_.createTextInfo();
  if (buildRenderer) scaledRenderer_ = text_.createRenderObject(textInfo_);

  text_.markupScale(1.f);
  text_.fontSize(size);
  text_.fontBorderWidth(borderWidth);
  text_.maxWidth(maxWidth);
  text_.maxHeight(maxHeight);
  text_.linePitch(linePitch);
  text_.sidePitch(sidePitch);
  text_.margin(margin);
}

void DxScriptTextObject::_UpdateRenderer() {
  if (change_ == 0) return;

  scaledRenderer_.reset();
  _BuildInfo(true); // (a renderer built from stale-scale info would be the wrong size, so both are always rebuilt)
  objRender_ = scaledRenderer_ ? MOVE(scaledRenderer_) : text_.createRenderObject(textInfo_);
  change_ = 0;
}

void DxScriptTextObject::SetText(const String &text) {
  size_t newHash = std::hash<String>{}(text);
  if (newHash == text_.textHash()) return;

  text_.textHash(newHash);
  text_.text(text);

  change_ = CHANGE_ALL;
}

Vec<size_t> DxScriptTextObject::GetTextCountCU() {
  _UpdateRenderer();

  size_t lineCount = textInfo_.GetLineCount();
  Vec<size_t> listCount;

  for (size_t iLine = 0; iLine < lineCount; ++iLine) {
    const TextLine &textLine = textInfo_.GetTextLine(iLine);
    listCount.push_back(textLine.glyphs.size());
  }

  return listCount;
}

void DxScriptTextObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(alpha))) << 24);
  SetVertexColor(color_);
}

void DxScriptTextObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(b)));
  SetVertexColor(color_);
}

int32_t DxScriptTextObject::GetTotalWidth() {
  if (change_ & CHANGE_INFO) {
    _BuildInfo(false);
    change_ &= (~CHANGE_INFO);
  }
  return static_cast<int32_t>(textInfo_.GetTotalWidth() / supersample_);
}

int32_t DxScriptTextObject::GetTotalHeight() {
  if (change_ & CHANGE_INFO) {
    _BuildInfo(false);
    change_ &= (~CHANGE_INFO);
  }
  return static_cast<int32_t>(textInfo_.GetTotalHeight() / supersample_);
}

void DxScriptTextObject::SetShader(Rc<Program> shader) {
  text_.shader(shader);
  change_ = CHANGE_ALL;
}

//****************************************************************************
// DxScriptObjectManager
//****************************************************************************
DxScriptObjectManager::FogData DxScriptObjectManager::fogData_ = {false, 0xffffffff, 0, 0};

DxScriptObjectManager::DxScriptObjectManager() {
  SetMaxObject(DEFAULT_CONTAINER_CAPACITY);

  // Default 64 sub-layers per RenderLayer (matching RenderLayerStack's default), grown on
  // demand the same way listUnusedIndex_/obj_ grow - see AddRenderObject.
  static constexpr size_t DEFAULT_SUBLAYER_COUNT = 64;
  for (size_t i = 0; i < LAYER_COUNT; ++i) {
    listObjRender_[i].resize(DEFAULT_SUBLAYER_COUNT);
  }

  totalObjectCreateCount_ = 0U;

  listDeleteObject_.reserve(512U);
}

DxScriptObjectManager::~DxScriptObjectManager() {}

bool DxScriptObjectManager::SetMaxObject(size_t size) {
  /*
  listUnusedIndex_.clear();
  for (size_t iObj = 0U; iObj < obj_.size(); ++iObj) {
          Rc<DxScriptObjectBase> obj = obj_[iObj];
          if (obj == nullptr) listUnusedIndex_.push_back(iObj);
  }
  */
  if (obj_.size() == 131072U) return false;
  size = std::min<size_t>(size, 131072U);

  for (size_t iObj = obj_.size(); iObj < size; ++iObj)
    listUnusedIndex_.push_back(static_cast<int>(iObj));
  obj_.resize(size, nullptr);
  generation_.resize(size, static_cast<u16>(nextFirstGeneration_));
  return true;
}

int DxScriptObjectManager::AddObject(Rc<DxScriptObjectBase> obj, bool bActivate) {
  int res = ID_INVALID;
  int slot = ID_INVALID;

  auto ExpandContainerCapacity = [&]() -> bool {
    size_t oldSize = obj_.size();
    bool res = SetMaxObject(oldSize * 2U);
    if (res)
      DNH_LOG_INFO(
        "DxScriptObjectManager: Object pool expansion. [{}->{}]", oldSize, obj_.size()
      );
    return res;
  };

  {
    do {
      if (listUnusedIndex_.size() == 0U) {
        if (!ExpandContainerCapacity()) break;
      }
      slot = listUnusedIndex_.front();
      listUnusedIndex_.pop_front();
    } while (obj_[slot]);

    if (slot != ID_INVALID && !obj_[slot]) {
      const int generation = generation_[slot];
      nextFirstGeneration_ = std::max(nextFirstGeneration_, (generation + 1) & GENERATION_MASK);
      res = (generation << SLOT_BITS) | slot;
      obj_[slot] = obj;

      if (bActivate) {
        obj->bActive_ = true;
        _PushActiveObject(obj);
      }
      obj->idObject_ = res;
      obj->manager_ = this;

      ++totalObjectCreateCount_;
    }
  }

  return res;
}

void DxScriptObjectManager::ActivateObject(int id, bool bActivate) {
  DxScriptObjectManager::ActivateObject(GetObject(id), bActivate);
}

void DxScriptObjectManager::ActivateObject(Rc<DxScriptObjectBase> obj, bool bActivate) {
  if (obj == nullptr || obj->IsDeleted()) return;

  if (bActivate && !obj->IsActive()) {
    obj->bActive_ = true;
    _PushActiveObject(obj);
  } else if (!bActivate) {
    obj->bActive_ = false;
  }
}

Vec<int> DxScriptObjectManager::GetValidObjectIdentifier() {
  Vec<int> res;

  for (auto &obj : obj_) {
    if (obj == nullptr) continue;
    res.push_back(obj->idObject_);
  }

  return res;
}

DxScriptObjectBase *DxScriptObjectManager::GetObjectPointer(int id) {
  if (id < 0) return nullptr;
  const size_t slot = id & SLOT_MASK;
  if (slot >= obj_.size()) return nullptr;

  // The ID must be the occupant's own: an older one of the same slot finds nothing
  DxScriptObjectBase *obj = obj_[slot].get();
  return obj && obj->idObject_ == id ? obj : nullptr;
}

void DxScriptObjectManager::_DeleteObject(int id) {
  Rc<DxScriptObjectBase> pObj = GetObject(id);
  if (pObj == nullptr) return;

  const int slot = id & SLOT_MASK;
  pObj->bDelete_ = true;
  generation_[slot] = static_cast<u16>((generation_[slot] + 1) & GENERATION_MASK);
  listUnusedIndex_.push_back(slot);

  obj_[slot] = nullptr;
  pObj->idObject_ = ID_INVALID;
}

// DeleteObject marks object for actual deletion at the start of the next frame
void DxScriptObjectManager::DeleteObject(int id) { DeleteObject(GetObjectPointer(id)); }

void DxScriptObjectManager::DeleteObject(Rc<DxScriptObjectBase> obj) { DeleteObject(obj.get()); }

void DxScriptObjectManager::DeleteObject(DxScriptObjectBase *obj) {
  if (obj == nullptr) return;
  obj->bDelete_ = true;
  obj->bActive_ = false;
  listDeleteObject_.push_back(obj->idObject_);
}

void DxScriptObjectManager::ClearObject() {
  for (size_t slot = 0; slot < obj_.size(); ++slot) {
    if (obj_[slot]) generation_[slot] = static_cast<u16>((generation_[slot] + 1) & GENERATION_MASK);
  }
  std::fill(obj_.begin(), obj_.end(), nullptr);
  listActiveObject_.clear();
  listCleanUpObject_.clear();

  listUnusedIndex_.clear();
  for (size_t iObj = 0; iObj < obj_.size(); ++iObj) {
    listUnusedIndex_.push_back(static_cast<int>(iObj));
  }
}

Rc<Program> DxScriptObjectManager::GetShader(const RenderLayer layer, const size_t subLayer) {
  return engine().frameRenderer().layers().subLayer(layer, subLayer).shaderOverride;
}

void DxScriptObjectManager::_PushActiveObject(const Rc<DxScriptObjectBase> &obj) {
  obj->bHasCleanUp_ = obj->HasCleanUp();
  listActiveObject_.push_back(obj);
  if (obj->bHasCleanUp_) listCleanUpObject_.push_back(obj);
}

void DxScriptObjectManager::WorkObject() {
  // listCleanUpObject_ is walked in step (read: its entry for the current object, if that has a clean-up; write: where kept
  // entries go), so it drops exactly the entries dropped here. A Work() may delete objects further on, which are dropped
  // when reached, and may add objects at the end of both lists, which this loop reaches too.
  size_t read = 0;
  size_t write = 0;
  for (auto itr = listActiveObject_.begin(); itr != listActiveObject_.end();) {
    DxScriptObjectBase *obj = itr->get();
    if (obj == nullptr || obj->IsDeleted()) {
      if (obj && obj->bHasCleanUp_) {
        assert(read < listCleanUpObject_.size() && listCleanUpObject_[read].get() == obj);
        ++read;
      }
      itr = listActiveObject_.erase(itr);
      continue;
    }
    if (obj->bHasCleanUp_) {
      assert(read < listCleanUpObject_.size() && listCleanUpObject_[read].get() == obj);
      if (write != read) listCleanUpObject_[write] = MOVE(listCleanUpObject_[read]);
      ++read;
      ++write;
    }
    obj->Work();
    ++(obj->frameExist_);
    ++itr;
  }
  assert(read == listCleanUpObject_.size());
  listCleanUpObject_.resize(write);
}

void DxScriptObjectManager::RenderObject() {
  PrepareRenderObject();

  // obj->Render() is DxScriptObjectBase::Render() (no-arg) - for every concrete DxScriptRenderObject
  // subclass this virtual-dispatches to DxScriptRenderObject::Render(), which is already the
  // collect-pass enqueue path (SetRenderState() then engine().frameRenderer().layers().enqueue()),
  // not an immediate draw - see Objects/DxObject.cpp's base-class implementation. Multi-
  // pass D3DX Effect techniques (effect->Begin/BeginPass/EndPass/End) have no OpenGL-renderer equivalent
  // and were dropped: one Program = one pass now, and a per-sub-layer shader override is applied
  // directly by FrameRenderer from SubLayer::shaderOverride (Graphics/FrameRenderer.cpp) rather
  // than anything this loop needs to do.
  for (size_t iLayer = 0; iLayer < LAYER_COUNT; ++iLayer) {
    Vec<RenderList> &sublayers = listObjRender_[iLayer];

    for (size_t iSub = 0; iSub < sublayers.size(); ++iSub) {
      RenderList &renderList = sublayers[iSub];

      for (auto &obj : renderList) {
        obj->Render();
      }
      renderList.Clear();
    }
  }
}

void DxScriptObjectManager::CleanupObject() {
  for (auto &obj : listCleanUpObject_) {
    if (obj) obj->CleanUp();
  }

  for (int id : listDeleteObject_) {
    _DeleteObject(id);
  }
  listDeleteObject_.clear();
}

void DxScriptObjectManager::RenderList::Add(Rc<DxScriptObjectBase> &ptr) {
  // The slots are kept from frame to frame; `size` counts those in use, whether this one is reused or new. (Counting only
  // the reused ones lost objects on every frame a list grew.)
  if (size < list.size())
    list[size] = ptr;
  else
    list.push_back(ptr);
  ++size;
}

void DxScriptObjectManager::RenderList::Clear() {
  size = 0U;
  std::fill(list.begin(), list.end(), nullptr);
}

void DxScriptObjectManager::PrepareRenderObject() {
  for (auto &obj : listActiveObject_) {
    if (obj == nullptr || obj->IsDeleted()) continue;
    // Some render objects don't use normal rendering, thus sorting isn't required for them
    if (!obj->HasNormalRendering()) continue;
    if (!obj->IsVisible()) continue;

    AddRenderObject(obj);
  }
}

void DxScriptObjectManager::AddRenderObject(Rc<DxScriptObjectBase> obj) {
  Vec<RenderList> &sublayers = listObjRender_[static_cast<size_t>(obj->GetRenderLayer())];

  size_t subLayer = obj->GetRenderSubLayer();
  if (subLayer >= sublayers.size()) sublayers.resize(subLayer + 1);

  sublayers[subLayer].Add(obj);
}

void DxScriptObjectManager::ClearRenderObject() {
  for (Vec<RenderList> &sublayers : listObjRender_) {
    for (RenderList &renderList : sublayers) {
      renderList.Clear();
    }
  }
}

void DxScriptObjectManager::SetShader(
  Rc<Program> shader, const RenderLayer layer, const size_t subLayerMin, const size_t subLayerMax
) {
  RenderLayerStack &layers = engine().frameRenderer().layers();
  for (size_t iSub = subLayerMin; iSub <= subLayerMax; ++iSub) {
    layers.subLayer(layer, iSub).shaderOverride = shader;
  }
}

void DxScriptObjectManager::ResetShader(const RenderLayer layer) {
  for (SubLayer &sub : engine().frameRenderer().layers().sublayers(layer)) sub.shaderOverride = nullptr;
}

void DxScriptObjectManager::ResetShader(const RenderLayer layer, const size_t subLayerMin, const size_t subLayerMax) {
  SetShader(nullptr, layer, subLayerMin, subLayerMax);
}

void DxScriptObjectManager::SetFogParam(bool bEnable, D3DCOLOR fogColor, float start, float end) {
  fogData_.enable = bEnable;
  fogData_.color = fogColor;
  fogData_.start = start;
  fogData_.end = end;
}
