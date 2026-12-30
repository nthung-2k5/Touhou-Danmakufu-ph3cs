#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/Types.hpp"

namespace danmakufu::script {
class ObjectManager;
class ObjectBase;

// The id of an object that does not exist (a failed AddObject(), a deleted object, "no target").
inline constexpr int ID_INVALID = -1;

//****************************************************************************
// ObjectBase
//****************************************************************************
class ObjectBase {
  friend ObjectManager;

protected:
  ObjectManager *manager_;

  int idObject_;
  TypeObject typeObject_;

  bool bDelete_;
  bool bActive_;
  bool bVisible_;
  bool bHasCleanUp_ = false; // HasCleanUp(), noted when the manager activates the object
  RenderLayer layer_{RenderLayer::World};
  u16 subLayer_{0};
  DrawKey drawKey_;

  uint32_t frameExist_;

public:
  ObjectBase();
  virtual ~ObjectBase();

  void SetObjectManager(ObjectManager *manager) { manager_ = manager; }

  virtual void Initialize() {}

  virtual void Clone(ObjectBase *src);

  virtual void Work() {}

  virtual void Render() {}

  virtual void SetRenderState() {}

  virtual void CleanUp() {}
  // True for a class whose CleanUp() does something: only those are visited by ObjectManager::CleanupObject()
  virtual bool HasCleanUp() const { return false; }

  virtual bool HasNormalRendering() { return false; }

  int GetObjectID() { return idObject_; }

  TypeObject GetObjectType() { return typeObject_; }

  bool IsDeleted() { return bDelete_; }

  bool IsActive() { return bActive_; }

  void SetActive(bool bActive) { bActive_ = bActive; }

  bool IsVisible() { return bVisible_; }

  void SetVisible(bool bVisible) { bVisible_ = bVisible; }

  // Replaces the legacy flat 0..100 render-priority bucket (Obj_SetRenderPriority/I) with
  // the (RenderLayer, subLayer) scheme - see graphics/RenderLayer.hpp.
  RenderLayer GetRenderLayer() const { return layer_; }

  void SetRenderLayer(RenderLayer layer) { layer_ = layer; }

  u16 GetRenderSubLayer() const { return subLayer_; }

  void SetRenderSubLayer(u16 subLayer) { subLayer_ = subLayer; }

  // Its place among the objects of its sub-layer (DrawSequence sets the ranks)
  const DrawKey &GetDrawKey() const { return drawKey_; }

  void SetDrawKey(const DrawKey &key) { drawKey_ = key; }

  uint32_t GetExistFrame() { return frameExist_; }

  // One more frame lived (the stage's object manager counts through WorkObject(); the registry of script objects through here)
  void AdvanceExistFrame() { ++frameExist_; }
};

//****************************************************************************
// DrawableObject
//****************************************************************************
class DrawableObject : public ObjectBase {

protected:
  bool bZWrite_;
  bool bZTest_;
  bool bFogEnable_;
  CullMode modeCulling_;

  vec3 position_{};
  vec3 angle_{};
  vec3 scale_{};
  BlendMode typeBlend_;

  ArgbColor color_;

  TextureFilter filterMin_;
  TextureFilter filterMag_;
  TextureFilter filterMip_;
  bool bVertexShaderMode_;
  bool bEnableMatrix_;

  Weak<DrawableObject> objRelative_;
  Rc<mat4> relativeMatrixCache_; // refreshed from objRelative_'s transform each SetRenderState()

  // The owned new-style render object this wrapper drives. Concrete subclasses construct the
  // matching type (Sprite2D, MeshPrimitive2D, ParticleList2D, ...) in their constructor.
  // SetRenderState() syncs the D3D9-shaped state above into it; Render() then enqueues it into
  // FrameRenderer's RenderLayerStack for FrameRenderer::render() to actually draw later that
  // frame - see graphics/RenderObject.hpp's record(cmd, pass, ctx), which only ever runs inside
  // an already-open render pass, never from here.
  Box<danmakufu::RenderObject> mRenderObject;

public:
  DrawableObject();

  virtual void Clone(ObjectBase *src);

  virtual void Render();

  virtual void SetRenderState();

  virtual bool HasNormalRendering() { return true; }

  virtual void SetX(float x) { position_.x = x; }

  virtual void SetY(float y) { position_.y = y; }

  virtual void SetZ(float z) { position_.z = z; }

  virtual void SetAngleX(float x) { angle_.x = static_cast<float>(Math::DegreeToRadian(x)); }

  virtual void SetAngleY(float y) { angle_.y = static_cast<float>(Math::DegreeToRadian(y)); }

  virtual void SetAngleZ(float z) { angle_.z = static_cast<float>(Math::DegreeToRadian(z)); }

  virtual void SetScaleX(float x) { scale_.x = x; }

  virtual void SetScaleY(float y) { scale_.y = y; }

  virtual void SetScaleZ(float z) { scale_.z = z; }

  virtual void SetColor(int r, int g, int b) = 0;
  virtual void SetAlpha(int alpha) = 0;
  // The colour and alpha as SetColor and SetAlpha left them (0xAARRGGBB)
  [[nodiscard]] ArgbColor GetColorARGB() const { return color_; }

  vec3 &GetPosition() { return position_; }

  vec3 &GetAngle() { return angle_; }

  vec3 &GetScale() { return scale_; }

  void SetPosition(const vec3 &pos) { position_ = pos; }

  void SetAngle(const vec3 &angle) { angle_ = angle; }

  void SetScale(const vec3 &scale) { scale_ = scale; }

  void SetFilteringMin(TextureFilter filter) { filterMin_ = filter; }

  void SetFilteringMag(TextureFilter filter) { filterMag_ = filter; }

  void SetFilteringMip(TextureFilter filter) { filterMip_ = filter; }

  void SetVertexShaderRendering(bool b) { bVertexShaderMode_ = b; }

  void SetLoadWorldMatrix(bool b) { bEnableMatrix_ = b; }

  void SetBlendType(BlendMode type) { typeBlend_ = type; }

  BlendMode GetBlendType() { return typeBlend_; }

  // Synced into mRenderObject->depthWrite/depthTest/cullMode every frame (SetRenderState(),
  // script/ScriptObject.cpp).
  void SetZWrite(bool enable) { bZWrite_ = enable; }

  bool GetZWrite() { return bZWrite_; }

  void SetZTest(bool enable) { bZTest_ = enable; }

  bool GetZTest() { return bZTest_; }

  void SetCullingMode(CullMode mode) { modeCulling_ = mode; }

  CullMode GetCullingMode() { return modeCulling_; }

  virtual void SetRenderTarget(Rc<Texture> texture) {};

  virtual Rc<Program> GetShader() { return nullptr; }

  virtual void SetShader(Rc<Program> shader) {};

  void SetRelativeObject(Weak<DrawableObject> id) { objRelative_ = id; }

  // The owned danmakufu::RenderObject this wrapper drives - null until Initialize() (or the
  // constructor, for the simple cases) has run. Concrete-typed accessors on each subclass
  // (e.g. SpriteObject2D::GetSpritePointer()) downcast this.
  danmakufu::RenderObject *GetOwnedRenderObject() { return mRenderObject.get(); }

  // This object's current world transform matrix, for another object positioned relative to it
  // (SetRelativeObject) to compose against - see SetRenderState()'s objRelative_ handling.
  // Default: derived from the single owned mRenderObject's own Transform. Subclasses that don't
  // drive exactly one owned render object (MeshObject owns several; TextObject
  // owns none directly) override this instead of leaving relative composition silently resolve
  // to identity.
  virtual Option<mat4> GetCurrentTransformMatrix() const {
    return mRenderObject ? Option<mat4>{mRenderObject->transform.toMatrix()} : None;
  }
};

//****************************************************************************
// ShaderObject
//	A bare shader-resource wrapper (ObjShader) - no owned RenderObject, so
//	the base class's Render()/SetRenderState() no-op on a null mRenderObject.
//****************************************************************************
class ShaderObject : public DrawableObject {
protected:
  Rc<Program> shader_;

public:
  ShaderObject();

  virtual void Clone(ObjectBase *src);

  virtual Rc<Program> GetShader() { return shader_; }

  virtual void SetShader(Rc<Program> shader) { shader_ = shader; }

  virtual void SetColor(int r, int g, int b) {}

  virtual void SetAlpha(int alpha) {}
};
} // namespace danmakufu::script
