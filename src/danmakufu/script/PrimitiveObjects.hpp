#pragma once

#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ScriptObject.hpp"

namespace danmakufu::script {
//****************************************************************************
// PrimitiveObject
//	Common base for the ObjPrim/ObjSprite family. The owned render object
//	(mRenderObject, declared on DrawableObject) is either a
//	RenderMesh<TVertex> (directly-editable vertices, see PrimitiveObject2D/3D)
//	or a Sprite2D/Sprite3D/SpriteList2D (fixed quad geometry, see
//	SpriteObject2D/3D). Sprite-backed subclasses have no per-vertex data, so
//	SetVertexPosition/UV/Alpha/Color on them are documented no-ops.
//	Texture/shader/render-target route through mRenderObject->material
//	uniformly since every owned type shares that field via RenderObject.
//****************************************************************************
class PrimitiveObject : public DrawableObject {

protected:
  vec2 angX_{};
  vec2 angY_{};
  vec2 angZ_{};

public:
  PrimitiveObject();

  virtual void Clone(ObjectBase *src);

  // Only meaningful for RenderMesh-backed subclasses (PrimitiveObject2D/3D); harmless
  // no-ops on Sprite-backed subclasses, which have a fixed quad topology.
  virtual void SetPrimitiveType(PrimitiveType type) {}

  virtual PrimitiveType GetPrimitiveType() { return PrimitiveType::TriangleList; }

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
  virtual ArgbColor GetVertexColor(size_t index) = 0;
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
// PrimitiveObject2D
//****************************************************************************
class PrimitiveObject2D : public PrimitiveObject {
public:
  PrimitiveObject2D();

  virtual void SetPrimitiveType(PrimitiveType type);
  virtual PrimitiveType GetPrimitiveType();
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
  virtual ArgbColor GetVertexColor(size_t index);

  void SetPermitCamera(bool bPermit);
  virtual vec3 GetVertexPosition(size_t index);
};

//****************************************************************************
// SpriteObject2D
//****************************************************************************
class SpriteObject2D : public PrimitiveObject2D {
public:
  SpriteObject2D();

  Sprite2D *GetSpritePointer() { return dynamic_cast<Sprite2D *>(mRenderObject.get()); }
};

//****************************************************************************
// SpriteListObject2D
//****************************************************************************
class SpriteListObject2D : public PrimitiveObject2D {
public:
  SpriteListObject2D();

  virtual void CleanUp();
  virtual bool HasCleanUp() const { return true; }

  // Every quad already carries the position/angle/scale and the colour it was added with (AddVertex), so
  // the list itself is drawn with an identity transform and in white - the object's own are only the NEXT quad's.
  virtual void SetRenderState();

  SpriteList2D *GetSpritePointer() { return dynamic_cast<SpriteList2D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  void AddVertex();
  void CloseVertex();
  void ClearVertexCount();
};

//****************************************************************************
// PrimitiveObject3D
//****************************************************************************
class PrimitiveObject3D : public PrimitiveObject {

public:
  PrimitiveObject3D();

  // Render() itself is the inherited base-class sync+enqueue path; this override exists only
  // for the comment in the .cpp explaining why a relative MeshObject doesn't compose
  // any better than a plain transform here (Mesh has no per-bone attachment points - see
  // graphics/Mesh.hpp - so there is no animation matrix to refresh relativeMatrixCache_ from).
  virtual void SetRenderState();

  virtual void SetPrimitiveType(PrimitiveType type);
  virtual PrimitiveType GetPrimitiveType();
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
  virtual ArgbColor GetVertexColor(size_t index);
  virtual vec3 GetVertexPosition(size_t index);
};

//****************************************************************************
// SpriteObject3D
//****************************************************************************
class SpriteObject3D : public PrimitiveObject3D {
public:
  SpriteObject3D();

  Sprite3D *GetSpritePointer() { return dynamic_cast<Sprite3D *>(mRenderObject.get()); }
};

//****************************************************************************
// TrajectoryObject3D
//	Owns a MeshPrimitive3D (RenderMesh<Vertex3D>) with PrimitiveType::LineStrip; no dedicated
//	Trajectory3D render-object type, so the point-history/complement/alpha-fade logic lives
//	directly on this wrapper - it rebuilds the owned mesh's vertex/index buffers whenever the point history or
//	either script-facing parameter changes (rebuildMesh()).
//
//	points_ is stored in absolute world space: Work() resolves this frame's head point (this
//	object's own position_, composed against a relative object's CURRENT transform if
//	SetRelativeObject was used - forcing that object's SetRenderState() first, exactly like
//	DrawableObject::SetRenderState()'s own relative-object handling does, so the sampled
//	transform isn't a frame stale) and appends it. Because the vertex buffer already holds
//	absolute positions, SetRenderState() is overridden to skip the generic position_/angle_/
//	scale_/relativeMatrix transform sync entirely (it would double-apply on top of what's
//	already baked into the points) - mirrors stage::CurveLaserObject's identical precedent
//	(stage/shot/CurveLaser.cpp).
//****************************************************************************
class TrajectoryObject3D : public PrimitiveObject {
protected:
  Vec<vec3> points_;
  float alphaVariation_{0.f}; // 0 = uniform opacity; 1 = tail fades fully to transparent
  int complementCount_{0};    // Catmull-Rom sub-segments inserted between each recorded pair

  void rebuildMesh();

public:
  TrajectoryObject3D();

  // Appends this frame's head point to the history, then rebuilds the line-strip mesh.
  // Render()/SetRenderState() (overridden below) are the sync+enqueue path.
  virtual void Work();

  virtual void SetRenderState();

  MeshPrimitive3D *GetRenderObject() { return dynamic_cast<MeshPrimitive3D *>(mRenderObject.get()); }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  // Script-facing API (ObjTrajectory3D_*) - seeds/reconfigures the
  // point history directly on this wrapper, not on the owned MeshPrimitive3D (which has no
  // concept of a trajectory, just raw vertex/index buffers).
  void SetInitialLine(const vec3 &pos1, const vec3 &pos2);
  [[nodiscard]] size_t GetPointCount() const { return points_.size(); }
  void SetAlphaVariation(float variation);
  void SetComplementCount(int count);

  virtual bool IsValidVertexIndex(size_t index) { return false; }

  virtual void SetVertexPosition(size_t index, float x, float y, float z) {};
  virtual void SetVertexUV(size_t index, float u, float v) {};
  virtual void SetVertexAlpha(size_t index, int alpha) {};
  virtual void SetVertexColor(size_t index, int r, int g, int b) {};

  virtual ArgbColor GetVertexColor(size_t index) { return 0xffffffff; };

  virtual vec3 GetVertexPosition(size_t index) { return vec3(0, 0, 0); }
};

//****************************************************************************
// ParticleListObject2D
//	Owns a ParticleList2D. Inherits SpriteObject2D purely for its
//	SetSourceRect/SetDestRect-shaped API surface - GetSpritePointer() (which
//	dynamic_casts to Sprite2D) returns null on these instances since the
//	owned object is actually a ParticleList2D; use GetParticlePointer().
//****************************************************************************
class ParticleListObject2D : public SpriteObject2D {
public:
  ParticleListObject2D();

  virtual void CleanUp();
  virtual bool HasCleanUp() const { return true; }

  virtual void SetAngleX(float x) { angle_.x = x; }

  virtual void SetAngleY(float y) { angle_.y = y; }

  virtual void SetAngleZ(float z) { angle_.z = z; }

  ParticleList2D *GetParticlePointer() { return dynamic_cast<ParticleList2D *>(mRenderObject.get()); }
};

//****************************************************************************
// ParticleListObject3D
//****************************************************************************
class ParticleListObject3D : public SpriteObject3D {
public:
  ParticleListObject3D();

  virtual void CleanUp();
  virtual bool HasCleanUp() const { return true; }

  virtual void SetAngleX(float x) { angle_.x = x; }

  virtual void SetAngleY(float y) { angle_.y = y; }

  virtual void SetAngleZ(float z) { angle_.z = z; }

  ParticleList3D *GetParticlePointer() { return dynamic_cast<ParticleList3D *>(mRenderObject.get()); }
};
} // namespace danmakufu::script
