#pragma once

#include "gstd/ScriptClient.hpp"

#include "../Graphics/DxText.hpp"
#include "../Graphics/Mesh.hpp"
#include "../Graphics/RenderObject.hpp"
#include "../Graphics/Texture.hpp"
#include "../Graphics/Types.hpp"
#include "DxUtility.hpp"
#include "Shapes.hpp"

namespace danmakufu {
class DxScript;
class DxScriptObjectManager;
class DxScriptObjectBase;

//****************************************************************************
// DxScriptObjectBase
//****************************************************************************
class DxScriptObjectBase {
  friend DxScript;
  friend DxScriptObjectManager;

protected:
  DxScriptObjectManager *manager_;

  int idObject_;
  TypeObject typeObject_;
  int64_t idScript_;

  bool bDelete_;
  bool bActive_;
  bool bVisible_;
  RenderLayer layer_{RenderLayer::World};
  u16 subLayer_{0};

  uint32_t frameExist_;

  HashMap<String, gstd::value> mapObjectValue_;
  HashMap<int64_t, gstd::value> mapObjectValueI_;

public:
  DxScriptObjectBase();
  virtual ~DxScriptObjectBase();

  void SetObjectManager(DxScriptObjectManager *manager) { manager_ = manager; }

  virtual void Initialize() {}

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work() {}

  virtual void Render() {}

  virtual void SetRenderState() {}

  virtual void CleanUp() {}

  virtual bool HasNormalRendering() { return false; }

  int GetObjectID() { return idObject_; }

  TypeObject GetObjectType() { return typeObject_; }

  int64_t GetScriptID() { return idScript_; }

  bool IsDeleted() { return bDelete_; }

  bool IsActive() { return bActive_; }

  void SetActive(bool bActive) { bActive_ = bActive; }

  bool IsVisible() { return bVisible_; }

  void SetVisible(bool bVisible) { bVisible_ = bVisible; }

  // Replaces the legacy flat 0..100 render-priority bucket (Obj_SetRenderPriority/I) with
  // the (RenderLayer, subLayer) scheme - see Graphics/RenderLayer.hpp.
  RenderLayer GetRenderLayer() { return layer_; }

  void SetRenderLayer(RenderLayer layer) { layer_ = layer; }

  u16 GetRenderSubLayer() { return subLayer_; }

  void SetRenderSubLayer(u16 subLayer) { subLayer_ = subLayer; }

  uint32_t GetExistFrame() { return frameExist_; }

  HashMap<String, gstd::value> &GetValueMap() { return mapObjectValue_; }

  HashMap<int64_t, gstd::value> &GetValueMapI() { return mapObjectValueI_; }
};

// Per-object directional lighting predates the global-only LightData/Graphics::lightState()
// model this session's renderer uses (see Graphics/UBO.hpp) - there is no per-object light
// state to point to anymore. Kept as an incomplete forward declaration purely so
// GcLib/DxScript.cpp's ObjRender_SetLighting* functions (unported D3D9 code, out of this pass's
// scope) still have a type to name; GetLightPointer() always returns nullptr now, so those
// functions' null-checked "if (auto objLight = ...)" bodies are unreachable dead code.
class DirectionalLightingState;

//****************************************************************************
// DxScriptRenderObject
//****************************************************************************
class DxScriptRenderObject : public DxScriptObjectBase {
  friend DxScript;

protected:
  bool bZWrite_;
  bool bZTest_;
  bool bFogEnable_;
  D3DCULL modeCulling_;

  vec3 position_{};
  vec3 angle_{};
  vec3 scale_{};
  BlendMode typeBlend_;

  D3DCOLOR color_;

  D3DTEXTUREFILTERTYPE filterMin_;
  D3DTEXTUREFILTERTYPE filterMag_;
  D3DTEXTUREFILTERTYPE filterMip_;
  bool bVertexShaderMode_;
  bool bEnableMatrix_;

  Weak<DxScriptRenderObject> objRelative_;
  Rc<mat4> relativeMatrixCache_; // refreshed from objRelative_'s transform each SetRenderState()

  // The owned new-style render object this wrapper drives. Concrete subclasses construct the
  // matching type (Sprite2D, MeshPrimitive2D, ParticleList2D, ...) in their constructor.
  // SetRenderState() syncs the D3D9-shaped state above into it; Render() then enqueues it into
  // FrameRenderer's RenderLayerStack for FrameRenderer::render() to actually draw later that
  // frame - see Graphics/RenderObject.hpp's record(cmd, pass, ctx), which only ever runs inside
  // an already-open render pass, never from here.
  Box<danmakufu::RenderObject> mRenderObject;

public:
  DxScriptRenderObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Render();

  virtual void SetRenderState();

  virtual bool HasNormalRendering() { return true; }

  virtual void SetX(float x) { position_.x = x; }

  virtual void SetY(float y) { position_.y = y; }

  virtual void SetZ(float z) { position_.z = z; }

  virtual void SetAngleX(float x) { angle_.x = Math::DegreeToRadian(x); }

  virtual void SetAngleY(float y) { angle_.y = Math::DegreeToRadian(y); }

  virtual void SetAngleZ(float z) { angle_.z = Math::DegreeToRadian(z); }

  virtual void SetScaleX(float x) { scale_.x = x; }

  virtual void SetScaleY(float y) { scale_.y = y; }

  virtual void SetScaleZ(float z) { scale_.z = z; }

  virtual void SetColor(int r, int g, int b) = 0;
  virtual void SetAlpha(int alpha) = 0;

  virtual DirectionalLightingState *GetLightPointer() { return nullptr; }

  vec3 &GetPosition() { return position_; }

  vec3 &GetAngle() { return angle_; }

  vec3 &GetScale() { return scale_; }

  void SetPosition(const vec3 &pos) { position_ = pos; }

  void SetAngle(const vec3 &angle) { angle_ = angle; }

  void SetScale(const vec3 &scale) { scale_ = scale; }

  void SetFilteringMin(D3DTEXTUREFILTERTYPE filter) { filterMin_ = filter; }

  void SetFilteringMag(D3DTEXTUREFILTERTYPE filter) { filterMag_ = filter; }

  void SetFilteringMip(D3DTEXTUREFILTERTYPE filter) { filterMip_ = filter; }

  void SetVertexShaderRendering(bool b) { bVertexShaderMode_ = b; }

  void SetLoadWorldMatrix(bool b) { bEnableMatrix_ = b; }

  void SetBlendType(BlendMode type) { typeBlend_ = type; }

  BlendMode GetBlendType() { return typeBlend_; }

  // Already synced into mRenderObject->depthWrite/depthTest/cullMode every frame
  // (SetRenderState(), GcLib/DxObject.cpp) - only public setters were missing (DxScript.cpp's
  // Func_ObjRender_SetZWrite/SetZTest/SetCullingMode write these fields directly as `friend
  // DxScript`, which the new .NET interop shim isn't).
  void SetZWrite(bool enable) { bZWrite_ = enable; }

  bool GetZWrite() { return bZWrite_; }

  void SetZTest(bool enable) { bZTest_ = enable; }

  bool GetZTest() { return bZTest_; }

  void SetCullingMode(D3DCULL mode) { modeCulling_ = mode; }

  D3DCULL GetCullingMode() { return modeCulling_; }

  virtual void SetRenderTarget(Rc<Texture> texture) {};

  virtual Rc<Program> GetShader() { return nullptr; }

  virtual void SetShader(Rc<Program> shader) {};

  void SetRelativeObject(Weak<DxScriptRenderObject> id) { objRelative_ = id; }

  // The owned danmakufu::RenderObject this wrapper drives - null until Initialize() (or the
  // constructor, for the simple cases) has run. Concrete-typed accessors on each subclass
  // (e.g. DxScriptSpriteObject2D::GetSpritePointer()) downcast this.
  danmakufu::RenderObject *GetOwnedRenderObject() { return mRenderObject.get(); }

  // This object's current world transform matrix, for another object positioned relative to it
  // (SetRelativeObject) to compose against - see SetRenderState()'s objRelative_ handling.
  // Default: derived from the single owned mRenderObject's own Transform. Subclasses that don't
  // drive exactly one owned render object (DxScriptMeshObject owns several; DxScriptTextObject
  // owns none directly) override this instead of leaving relative composition silently resolve
  // to identity.
  virtual Option<mat4> GetCurrentTransformMatrix() const {
    return mRenderObject ? Option<mat4>{mRenderObject->transform.toMatrix()} : None;
  }
};

//****************************************************************************
// DxScriptShaderObject
//	A bare shader-resource wrapper (ObjShader) - no owned RenderObject, so
//	the base class's Render()/SetRenderState() no-op on a null mRenderObject.
//****************************************************************************
class DxScriptShaderObject : public DxScriptRenderObject {
protected:
  Rc<Program> shader_;

public:
  DxScriptShaderObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual Rc<Program> GetShader() { return shader_; }

  virtual void SetShader(Rc<Program> shader) { shader_ = shader; }

  virtual void SetColor(int r, int g, int b) {}

  virtual void SetAlpha(int alpha) {}
};

//****************************************************************************
// DxScriptPrimitiveObject
//	Common base for the ObjPrim/ObjSprite family. The owned render object
//	(mRenderObject, declared on DxScriptRenderObject) is either a
//	RenderMesh<TVertex> (directly-editable vertices, see PrimitiveObject2D/3D)
//	or a Sprite2D/Sprite3D/SpriteList2D (fixed quad geometry, see
//	SpriteObject2D/3D). Sprite-backed subclasses have no per-vertex data, so
//	SetVertexPosition/UV/Alpha/Color on them are documented no-ops.
//	Texture/shader/render-target route through mRenderObject->material
//	uniformly since every owned type shares that field via RenderObject.
//****************************************************************************
class DxScriptPrimitiveObject : public DxScriptRenderObject {
  friend DxScript;

protected:
  vec2 angX_{};
  vec2 angY_{};
  vec2 angZ_{};

public:
  DxScriptPrimitiveObject();

  virtual void Clone(DxScriptObjectBase *src);

  // Only meaningful for RenderMesh-backed subclasses (PrimitiveObject2D/3D); harmless
  // no-ops on Sprite-backed subclasses, which have a fixed quad topology.
  virtual void SetPrimitiveType(D3DPRIMITIVETYPE type) {}

  virtual D3DPRIMITIVETYPE GetPrimitiveType() { return D3DPT_TRIANGLELIST; }

  virtual void SetVertexCount(size_t count) {}

  virtual size_t GetVertexCount() { return 0; }

  Rc<Texture> GetTexture() { return mRenderObject ? mRenderObject->material.texture : nullptr; }

  virtual void SetTexture(Rc<Texture> texture) {
    if (mRenderObject) mRenderObject->material.texture = texture;
  }

  virtual bool IsValidVertexIndex(size_t index) = 0;
  virtual void SetVertexPosition(size_t index, float x, float y, float z) = 0;
  virtual void SetVertexUV(size_t index, float u, float v) = 0;
  virtual void SetVertexAlpha(size_t index, int alpha) = 0;
  virtual void SetVertexColor(size_t index, int r, int g, int b) = 0;
  virtual D3DCOLOR GetVertexColor(size_t index) = 0;
  virtual vec3 GetVertexPosition(size_t index) = 0;

  virtual void SetRenderTarget(Rc<Texture> texture) {
    if (mRenderObject) mRenderObject->material.renderTarget = texture;
  }

  virtual Rc<Program> GetShader() { return mRenderObject ? mRenderObject->material.shader : nullptr; }

  virtual void SetShader(Rc<Program> shader) {
    if (mRenderObject) mRenderObject->material.shader = shader;
  }

  virtual void SetAngleX(float x);
  virtual void SetAngleY(float y);
  virtual void SetAngleZ(float z);

  virtual void SetAngle(const vec3 &angle) {
    SetAngleX(angle.x);
    SetAngleY(angle.y);
    SetAngleZ(angle.z);
  }
};

//****************************************************************************
// DxScriptPrimitiveObject2D
//****************************************************************************
class DxScriptPrimitiveObject2D : public DxScriptPrimitiveObject {
public:
  DxScriptPrimitiveObject2D();

  virtual void SetPrimitiveType(D3DPRIMITIVETYPE type);
  virtual D3DPRIMITIVETYPE GetPrimitiveType();
  virtual void SetVertexCount(size_t count);
  virtual size_t GetVertexCount();

  MeshPrimitive2D *GetRenderObject() { return dynamic_cast<MeshPrimitive2D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  virtual bool IsValidVertexIndex(size_t index);
  virtual void SetVertexPosition(size_t index, float x, float y, float z);
  virtual void SetVertexUV(size_t index, float u, float v);
  virtual void SetVertexAlpha(size_t index, int alpha);
  virtual void SetVertexColor(size_t index, int r, int g, int b);
  virtual D3DCOLOR GetVertexColor(size_t index);

  void SetPermitCamera(bool bPermit);
  virtual vec3 GetVertexPosition(size_t index);
};

//****************************************************************************
// DxScriptSpriteObject2D
//****************************************************************************
class DxScriptSpriteObject2D : public DxScriptPrimitiveObject2D {
public:
  DxScriptSpriteObject2D();

  Sprite2D *GetSpritePointer() { return dynamic_cast<Sprite2D *>(mRenderObject.get()); }
};

//****************************************************************************
// DxScriptSpriteListObject2D
//****************************************************************************
class DxScriptSpriteListObject2D : public DxScriptPrimitiveObject2D {
public:
  DxScriptSpriteListObject2D();

  virtual void CleanUp();

  // Every quad already carries the position/angle/scale it was added with (AddVertex), so the list
  // itself is drawn with an identity transform - the object's own Position is only the NEXT vertex's.
  virtual void SetRenderState();

  SpriteList2D *GetSpritePointer() { return dynamic_cast<SpriteList2D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  void AddVertex();
  void CloseVertex();
  void ClearVertexCount();
};

//****************************************************************************
// DxScriptPrimitiveObject3D
//****************************************************************************
class DxScriptPrimitiveObject3D : public DxScriptPrimitiveObject {
  friend DxScript;

public:
  DxScriptPrimitiveObject3D();

  // Render() itself is the inherited base-class sync+enqueue path; this override exists only
  // for the comment in the .cpp explaining why a relative DxScriptMeshObject doesn't compose
  // any better than a plain transform here (Mesh has no per-bone attachment points - see
  // Graphics/Mesh.hpp - so there is no animation matrix to refresh relativeMatrixCache_ from).
  virtual void SetRenderState();

  virtual void SetPrimitiveType(D3DPRIMITIVETYPE type);
  virtual D3DPRIMITIVETYPE GetPrimitiveType();
  virtual void SetVertexCount(size_t count);
  virtual size_t GetVertexCount();

  MeshPrimitive3D *GetRenderObject() { return dynamic_cast<MeshPrimitive3D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  virtual bool IsValidVertexIndex(size_t index);
  virtual void SetVertexPosition(size_t index, float x, float y, float z);
  virtual void SetVertexUV(size_t index, float u, float v);
  virtual void SetVertexAlpha(size_t index, int alpha);
  virtual void SetVertexColor(size_t index, int r, int g, int b);
  virtual D3DCOLOR GetVertexColor(size_t index);
  virtual vec3 GetVertexPosition(size_t index);
};

//****************************************************************************
// DxScriptSpriteObject3D
//****************************************************************************
class DxScriptSpriteObject3D : public DxScriptPrimitiveObject3D {
public:
  DxScriptSpriteObject3D();

  Sprite3D *GetSpritePointer() { return dynamic_cast<Sprite3D *>(mRenderObject.get()); }
};

//****************************************************************************
// DxScriptTrajectoryObject3D
//	Owns a MeshPrimitive3D (RenderMesh<Vertex3D>) with PrimitiveType::LineStrip; no dedicated
//	Trajectory3D render-object type exists (see plan M2.1), so the point-history/complement/
//	alpha-fade logic that the old D3D9 Trajectory3D class owned lives directly on this wrapper
//	instead - it rebuilds the owned mesh's vertex/index buffers whenever the point history or
//	either script-facing parameter changes (rebuildMesh()).
//
//	points_ is stored in absolute world space: Work() resolves this frame's head point (this
//	object's own position_, composed against a relative object's CURRENT transform if
//	SetRelativeObject was used - forcing that object's SetRenderState() first, exactly like
//	DxScriptRenderObject::SetRenderState()'s own relative-object handling does, so the sampled
//	transform isn't a frame stale) and appends it. Because the vertex buffer already holds
//	absolute positions, SetRenderState() is overridden to skip the generic position_/angle_/
//	scale_/relativeMatrix transform sync entirely (it would double-apply on top of what's
//	already baked into the points) - mirrors StgCurveLaserObject's identical precedent
//	(Common/StgShot.cpp, M2.4).
//****************************************************************************
class DxScriptTrajectoryObject3D : public DxScriptPrimitiveObject {
protected:
  Vec<vec3> points_;
  float alphaVariation_{0.f}; // 0 = uniform opacity; 1 = tail fades fully to transparent
  int complementCount_{0};    // Catmull-Rom sub-segments inserted between each recorded pair

  void rebuildMesh();

public:
  DxScriptTrajectoryObject3D();

  // Appends this frame's head point to the history, then rebuilds the line-strip mesh.
  // Render()/SetRenderState() (overridden below) are the sync+enqueue path.
  virtual void Work();

  virtual void SetRenderState();

  MeshPrimitive3D *GetRenderObject() { return dynamic_cast<MeshPrimitive3D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  // Script-facing API (GcLib/DxScript.cpp's Func_ObjTrajectory3D_*) - seeds/reconfigures the
  // point history directly on this wrapper, not on the owned MeshPrimitive3D (which has no
  // concept of a trajectory, just raw vertex/index buffers).
  void SetInitialLine(const vec3 &pos1, const vec3 &pos2);
  void SetAlphaVariation(float variation);
  void SetComplementCount(int count);

  virtual bool IsValidVertexIndex(size_t index) { return false; }

  virtual void SetVertexPosition(size_t index, float x, float y, float z) {};
  virtual void SetVertexUV(size_t index, float u, float v) {};
  virtual void SetVertexAlpha(size_t index, int alpha) {};
  virtual void SetVertexColor(size_t index, int r, int g, int b) {};

  virtual D3DCOLOR GetVertexColor(size_t index) { return 0xffffffff; };

  virtual vec3 GetVertexPosition(size_t index) { return vec3(0, 0, 0); }
};

//****************************************************************************
// DxScriptParticleListObject2D
//	Owns a ParticleList2D. Inherits DxScriptSpriteObject2D purely for its
//	SetSourceRect/SetDestRect-shaped API surface - GetSpritePointer() (which
//	dynamic_casts to Sprite2D) returns null on these instances since the
//	owned object is actually a ParticleList2D; use GetParticlePointer().
//****************************************************************************
class DxScriptParticleListObject2D : public DxScriptSpriteObject2D {
public:
  DxScriptParticleListObject2D();

  virtual void CleanUp();

  virtual void SetAngleX(float x) { angle_.x = x; }

  virtual void SetAngleY(float y) { angle_.y = y; }

  virtual void SetAngleZ(float z) { angle_.z = z; }

  ParticleList2D *GetParticlePointer() { return dynamic_cast<ParticleList2D *>(mRenderObject.get()); }
};

//****************************************************************************
// DxScriptParticleListObject3D
//****************************************************************************
class DxScriptParticleListObject3D : public DxScriptSpriteObject3D {
public:
  DxScriptParticleListObject3D();

  virtual void CleanUp();

  virtual void SetAngleX(float x) { angle_.x = x; }

  virtual void SetAngleY(float y) { angle_.y = y; }

  virtual void SetAngleZ(float z) { angle_.z = z; }

  ParticleList3D *GetParticlePointer() { return dynamic_cast<ParticleList3D *>(mRenderObject.get()); }
};

//****************************************************************************
// DxScriptMeshObject
//	Owns one MeshPrimitive3D per material bucket of its assigned Mesh asset (Graphics/Mesh.hpp,
//	Assimp-based - see plan M2.6). Each instance gets its own private copies of the bucket
//	geometry (SetMesh() copies vertex/index data out of the shared, cached Mesh asset) -
//	RenderObject instances carry per-instance transform/material state that would corrupt across
//	instances if the same buckets were enqueued by two different script objects sharing one
//	Mesh (same class of bug fixed for StgItemManager's SpriteList2D in M2.4). No per-object
//	mRenderObject (stays null, like DxScriptTextObject) - Render() enqueues every owned instance
//	directly instead of going through the generic single-object base-class path.
//
//	No skeletal/bone animation - anime_/time_/bCoordinate2D_ are kept as inert state purely so
//	the SetAnimation/SetCoordinate2D script functions keep compiling (see Mesh.hpp for why this
//	isn't a new regression). SetX/Y/Z/AngleX/Y/Z/ScaleX/Y/Z are all inherited unchanged from
//	DxScriptRenderObject - unlike the old D3D9 code, there's no cos/sin angle cache to maintain.
//****************************************************************************
class DxScriptMeshObject : public DxScriptRenderObject {
  friend DxScript;

  struct MeshInstance {
    Box<MeshPrimitive3D> renderMesh;
    Rc<Texture> texture;
  };

protected:
  Rc<Mesh> mesh_;
  Vec<MeshInstance> instances_;
  Rc<Program> shader_;

  int time_;
  String anime_;
  bool bCoordinate2D_;

public:
  DxScriptMeshObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Render();
  virtual void SetRenderState();

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  void SetMesh(Rc<Mesh> mesh);

  Rc<Mesh> GetMesh() { return mesh_; }

  int GetAnimeFrame() { return time_; }

  String &GetAnimeName() { return anime_; }

  virtual Rc<Program> GetShader() { return shader_; }

  virtual void SetShader(Rc<Program> shader) { shader_ = shader; }

  // Overridden since this class owns several MeshPrimitive3D instances rather than a single
  // mRenderObject (which stays null here) - derives the matrix directly from this object's own
  // D3D9-shaped position_/angle_/scale_ fields instead.
  virtual Option<mat4> GetCurrentTransformMatrix() const {
    Transform t;
    t.position = vec3(position_.x, position_.y, position_.z);
    t.angle = vec3(angle_.x, angle_.y, angle_.z);
    t.scale = vec3(scale_.x, scale_.y, scale_.z);
    return t.toMatrix();
  }
};

//****************************************************************************
// DxScriptTextObject
//****************************************************************************
// Owns a danmakufu::Text (the layout+glyph engine, Graphics/DxText.hpp) rather than a
// mRenderObject (DxScriptRenderObject's base-class field stays null here) - Text's own
// TextRenderObject holds one Sprite2D per glyph, so Render() enqueues those directly instead of
// going through the base class's generic single-mRenderObject enqueue path.
class DxScriptTextObject : public DxScriptRenderObject {
  friend DxScript;

private:
  enum : byte {
    CHANGE_INFO = 0x01,
    CHANGE_RENDERER = 0x02,
    CHANGE_ALL = CHANGE_INFO | CHANGE_RENDERER,
  };

protected:
  byte change_;

  Text text_;
  TextInfo textInfo_;
  Rc<TextRenderObject> objRender_;

  vec2 center_{}; // Transformation center
  bool bAutoCenter_;

  float supersample_{1.f}; // small text is built this many times larger and drawn scaled down
  Rc<TextRenderObject> scaledRenderer_; // built together with the info while the settings are scaled

  void _BuildInfo();
  void _UpdateRenderer();

public:
  DxScriptTextObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Render();

  virtual void SetRenderState() {}

  void SetText(const String &text);

  String GetText() { return String(text_.text()); }

  Vec<size_t> GetTextCountCU();
  int32_t GetTotalWidth();
  int32_t GetTotalHeight();

  void SetFontType(const String &type) {
    // No GDI typeface-name lookup anymore - the new SDL_ttf-based Text loads fonts from files
    // (TextRenderer::addFontFromFile) rather than resolving an installed font by face name.
    // Documented no-op; breaking change accepted per the M2.5 plan.
  }

  void SetFontSize(int32_t size) {
    if (size == text_.fontSize()) return;
    text_.fontSize(size);
    change_ = CHANGE_ALL;
  }

  void SetFontWeight(int32_t weight) {
    // SDL_ttf fonts don't expose a settable numeric weight (GetWeight() only reflects the
    // loaded font file) - approximate the old "heavier = bold" behavior via the style flag.
    text_.isFontBold(weight >= 700);
    change_ = CHANGE_ALL;
  }

  void SetFontItalic(bool bItalic) {
    if (bItalic == text_.isFontItalic()) return;
    text_.isFontItalic(bItalic);
    change_ = CHANGE_ALL;
  }

  void SetFontUnderLine(bool bLine) {
    if (bLine == text_.isFontUnderline()) return;
    text_.isFontUnderLine(bLine);
    change_ = CHANGE_ALL;
  }

  void SetFontColorTop(byte r, byte g, byte b) {
    text_.fontTopColor(u8color4(r, g, b, text_.font().color.first.a()));
    change_ = CHANGE_ALL;
  }

  void SetFontColorBottom(byte r, byte g, byte b) {
    text_.fontBottomColor(u8color4(r, g, b, text_.font().color.second.a()));
    change_ = CHANGE_ALL;
  }

  void SetFontBorderWidth(int32_t width) {
    text_.fontBorderWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetFontBorderType(TextBorderType type) {
    text_.fontBorderType(type);
    change_ = CHANGE_ALL;
  }

  void SetFontBorderColor(byte r, byte g, byte b) {
    text_.fontBorderColor(u8color4(r, g, b, text_.font().borderColor.a()));
    change_ = CHANGE_ALL;
  }

  // No GDI charset selector in the new UTF-8/SDL_ttf pipeline. Documented no-op, kept so the
  // Obj_SetFontCharset script binding (GcLib/DxScript.cpp) still has something to call.
  void SetCharset(u8 set) {}

  void SetMaxWidth(int32_t width) {
    text_.maxWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetMaxHeight(int32_t height) {
    text_.maxHeight(height);
    change_ = CHANGE_ALL;
  }

  void SetLinePitch(float pitch) {
    text_.linePitch(pitch);
    change_ = CHANGE_ALL;
  }

  void SetSidePitch(float pitch) {
    text_.sidePitch(pitch);
    change_ = CHANGE_ALL;
  }

  void SetFixedWidth(float width) {
    text_.fixedWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetHorizontalAlignment(TextAlignment value) {
    text_.horizontalAlignment(value);
    change_ = CHANGE_ALL;
  }

  void SetVerticalAlignment(TextAlignment value) {
    text_.verticalAlignment(value);
    change_ = CHANGE_ALL;
  }

  void SetPermitCamera(bool bPermit) { text_.isPermitCamera(bPermit); }

  void SetSyntacticAnalysis(bool bEnable) { text_.isSyntacticAnalysis(bEnable); }

  virtual void SetAlpha(int alpha);
  virtual void SetColor(int r, int g, int b);

  void SetVertexColor(D3DCOLOR color) { text_.vertexColor(DxMath::ARGBToColor(color)); }

  virtual void SetShader(Rc<Program> shader);
};

// Sound scripting (ObjSound_*, PlayBGM/PlaySE, ...) is removed: the old DirectSound-based
// SoundPlayer/SoundSourceData/DirectSoundManager no longer exist; the audio system is being rebuilt
// on Audio/AudioManager and will get a C# API instead.

//****************************************************************************
// DxScriptObjectManager
//****************************************************************************
class DxScriptObjectManager {
  friend DxScriptObjectBase;

public:
  // Note: DxScriptObjectBase::Render() (no-arg, obj->Render()) virtual-dispatches to
  // DxScriptRenderObject::Render() for every concrete render-object subclass, which is already
  // the collect-pass enqueue path (SetRenderState() then FrameRenderer::instance().layers().
  // enqueue()) - see GcLib/DxObject.cpp's base-class implementation (M2.1/M2.2). What changed
  // here is only *how objects are bucketed for draw order*: by (RenderLayer, subLayer) instead
  // of a single flat 0..100 priority index - see RenderLayer/subLayer on DxScriptObjectBase.
  struct RenderList {
    Vec<Rc<DxScriptObjectBase>> list;
    size_t size = 0;

    void Add(Rc<DxScriptObjectBase> &ptr);
    void Clear();

    Vec<Rc<DxScriptObjectBase>>::const_iterator begin() { return list.cbegin(); }

    Vec<Rc<DxScriptObjectBase>>::const_iterator end() { return begin() + size; }
  };

  struct FogData {
    bool enable;
    D3DCOLOR color;
    float start;
    float end;
  };

  enum : size_t {
    DEFAULT_CONTAINER_CAPACITY = 16384U,
  };

protected:
  static FogData fogData_;

protected:
  size_t totalObjectCreateCount_;
  std::list<int> listUnusedIndex_;

  Vec<Rc<DxScriptObjectBase>> obj_;
  std::list<Rc<DxScriptObjectBase>> listActiveObject_;
  Vec<int> listDeleteObject_;


  // One growable bucket array per RenderLayer (indexed by subLayer), replacing the old flat
  // 101-entry Vec<RenderList> indexed by priRender_. Per-sub-layer shader override no longer
  // has its own cache here (see SetShader/GetShader below) - it reads/writes
  // FrameRenderer::instance().layers().subLayer(layer, sub).shaderOverride directly, the same
  // storage FrameRenderer itself applies at draw time (Graphics/RenderLayer.hpp's SubLayer).
  static constexpr size_t LAYER_COUNT = static_cast<size_t>(RenderLayer::Count);
  Array<Vec<RenderList>, LAYER_COUNT> listObjRender_;

  void _SetObjectID(DxScriptObjectBase *obj, int index) {
    obj->idObject_ = index;
    obj->manager_ = this;
  }

  void _DeleteObject(int id);

public:
  DxScriptObjectManager();
  virtual ~DxScriptObjectManager();

  size_t GetMaxObject() { return obj_.size(); }

  bool SetMaxObject(size_t size);

  size_t GetAliveObjectCount() { return listActiveObject_.size(); }

  virtual int AddObject(Rc<DxScriptObjectBase> obj, bool bActivate = true);
  // void AddObject(int id, Rc<DxScriptObjectBase> obj, bool bActivate = true);
  void ActivateObject(int id, bool bActivate);
  void ActivateObject(Rc<DxScriptObjectBase> obj, bool bActivate);

  Rc<DxScriptObjectBase> GetObject(int id) { return ((id < 0 || id >= obj_.size()) ? nullptr : obj_[id]); }

  Vec<int> GetValidObjectIdentifier();

  DxScriptObjectBase *GetObjectPointer(int id);
  virtual void DeleteObject(int id);
  virtual void DeleteObject(Rc<DxScriptObjectBase> obj);
  virtual void DeleteObject(DxScriptObjectBase *obj);

  void ClearObject();
  void DeleteObjectByScriptID(int64_t idScript);
  void OrphanObjectByScriptID(int64_t idScript);
  Vec<int> GetObjectByScriptID(int64_t idScript);

  void AddRenderObject(Rc<DxScriptObjectBase> obj);
  void WorkObject();
  virtual void RenderObject();
  void CleanupObject();

  virtual void PrepareRenderObject();
  void ClearRenderObject();

  Vec<RenderList> *GetRenderObjectListPointer(RenderLayer layer) { return &listObjRender_[static_cast<size_t>(layer)]; }

  void SetShader(Rc<Program> shader, RenderLayer layer, size_t subLayerMin, size_t subLayerMax);
  void ResetShader(RenderLayer layer);
  void ResetShader(RenderLayer layer, size_t subLayerMin, size_t subLayerMax);
  Rc<Program> GetShader(RenderLayer layer, size_t subLayer);


  size_t GetTotalObjectCreateCount() { return totalObjectCreateCount_; }

  static void SetFogParam(bool bEnable, D3DCOLOR fogColor, float start, float end);

  static FogData *GetFogData() { return &fogData_; }

  static bool IsFogEnable() { return fogData_.enable; }

  static D3DCOLOR GetFogColor() { return fogData_.color; }

  static float GetFogStart() { return fogData_.start; }

  static float GetFogEnd() { return fogData_.end; }
};
} // namespace danmakufu