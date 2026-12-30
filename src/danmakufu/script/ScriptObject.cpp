#include "danmakufu/script/ScriptObject.hpp"

#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ColorMath.hpp"

using namespace danmakufu;
using namespace danmakufu::script;

//****************************************************************************
// ObjectBase
//****************************************************************************
ObjectBase::ObjectBase() {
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

ObjectBase::~ObjectBase() {
  // if (manager_ != nullptr && idObject_ != ID_INVALID)
  //	manager_->listUnusedIndex_.push_back(idObject_);
}

void ObjectBase::Clone(ObjectBase *src) {
  bActive_ = src->bActive_;
  bVisible_ = src->bVisible_;
  layer_ = src->layer_;
  subLayer_ = src->subLayer_;
  frameExist_ = src->frameExist_;
}

//****************************************************************************
// DrawableObject
//****************************************************************************
DrawableObject::DrawableObject() {
  bZWrite_ = false;
  bZTest_ = false;
  bFogEnable_ = false;
  typeBlend_ = BlendMode::ALPHA;
  modeCulling_ = CullMode::NONE;
  position_ = vec3(0.0f, 0.0f, 0.0f);
  angle_ = vec3(0.0f, 0.0f, 0.0f);
  scale_ = vec3(1.0f, 1.0f, 1.0f);

  color_ = 0xffffffff;

  filterMin_ = TextureFilter::Linear;
  filterMag_ = TextureFilter::Linear;
  filterMip_ = TextureFilter::None;
  bVertexShaderMode_ = false;
  bEnableMatrix_ = true;
}

void DrawableObject::Clone(ObjectBase *_src) {
  ObjectBase::Clone(_src);

  auto src = (DrawableObject *)_src;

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
void DrawableObject::SetRenderState() {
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

// The legacy immediate-mode draw call is now a collect-pass enqueue: FrameRenderer::render()
// is the only place a render pass may open (see graphics/FrameRenderer.cpp), so this must run
// while the frame's objects are collected, before MainWindow::loop() acquires the command buffer.
void DrawableObject::Render() {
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
// ShaderObject
//****************************************************************************
ShaderObject::ShaderObject() { typeObject_ = TypeObject::Shader; }

void ShaderObject::Clone(ObjectBase *_src) {
  DrawableObject::Clone(_src);

  auto src = (ShaderObject *)_src;

  // Program is an immutable compiled asset (graphics/Shader.hpp) - sharing the reference is
  // equivalent to the old deep-copy-by-source-data behavior, without a data-copy API to call.
  shader_ = src->shader_;
}
