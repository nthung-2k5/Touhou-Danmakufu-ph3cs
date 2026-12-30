#pragma once

#include "danmakufu/script/DrawSequence.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/interop/Interop.hpp"

namespace danmakufu {
class ScriptWorld;

//****************************************************************************
// ScriptObjectRegistry
//	Handle table for script::DrawableObject instances driven directly by the scripts.
//	script::DrawableObject::Render()/SetRenderState() don't touch manager_/idObject_ internally,
//	so objects can be driven from here without going through a script::ObjectManager.
//
//	Objects registered here are rendered automatically once per frame (renderAll(), called from
//	the running scene right after ScriptHost::tick()) rather than requiring an explicit
//	script-side render call - like real Danmakufu, where objects draw themselves once created
//	and positioned. They are enqueued during the collect pass, before FrameRenderer::render()
//	opens its render pass.
//****************************************************************************
class ScriptObjectRegistry final {
  friend class ScriptWorld; // the one owner: ScriptWorld::objects()
  ScriptObjectRegistry() = default;

  // Rc<T>, not Box<T> - SetRelativeObject (below) needs to hand out a Weak<script::DrawableObject>
  // to another object, which requires shared ownership here.
  struct Entry {
    Rc<script::DrawableObject> object;
    ResourceScope scope{ResourceScope::Package};
  };

  HashMap<int32_t, Entry> mObjects;
  int32_t mNextHandle = 1;

  // The handles in the order the objects were made. Objects of one layer and render priority are drawn in the order they
  // are enqueued, which has to be creation order (as in the original, where equal render priorities draw in the order
  // the objects were created); the hash map above iterates in no useful order. Handles of removed objects are dropped
  // from here the next time renderAll() walks it.
  // (A script can change the drawing order: that is mDrawSequence's and the renderer's matter. This one is also the order the
  // objects are updated in, and stays.)
  Vec<int32_t> mOrder;

  script::DrawSequence mDrawSequence;
  bool mHudVisible{true}; // whether the objects of ResourceScope::Hud are drawn

  [[nodiscard]] Vec<script::ObjectBase *> living() const;

public:
  int32_t add(Rc<script::DrawableObject> obj);
  void remove(int32_t handle);
  script::DrawableObject *get(int32_t handle);
  // For SetRelativeObject - a weak reference another object's objRelative_ can safely outlive
  // this one being deleted (Weak<T>::lock() then just fails, as the original's
  // ObjRender_SetRelativeObject did for an object that no longer existed).
  Weak<script::DrawableObject> getWeak(int32_t handle);
  void renderAll();

  // Shows or hides everything the package's HUD made (ResourceScope::Hud); each object keeps its own visibility.
  void setHudVisible(const bool visible) { mHudVisible = visible; }

  // script::DrawSequence's moves, by handle. False if an object is gone, or is its own target.
  bool bringToFront(int32_t handle);
  bool sendToBack(int32_t handle);
  bool bringInFrontOf(int32_t handle, int32_t target);
  bool sendBehind(int32_t handle, int32_t target);

  // Removes only objects owned by `scope` (e.g. ResourceScope::Stage on stage teardown).
  void clearScope(ResourceScope scope);

  // Must run while the GL context is alive - a script-created object (e.g. script::SpriteObject2D)
  // owns a danmakufu::RenderObject which in turn owns GPU buffers (GraphicsBuffer).
  // ScriptWorld::reset() and ~ScriptWorld() call it.
  void clear() {
    mObjects.clear();
    mOrder.clear();
    mDrawSequence = {};
    mHudVisible = true;
  }
};
} // namespace danmakufu

//****************************************************************************
// C-ABI shim
//	Calls straight into the script::DrawableObject-family methods (script/ScriptObject.hpp).
//
//	Organized in three tiers, matching the DxObject.hpp class hierarchy:
//	  1. Generic (Dnh_Object_*) - declared on script::DrawableObject/script::ObjectBase itself, so
//	     they work on a handle of ANY concrete type via the base-class pointer + virtual dispatch.
//	  2. script::PrimitiveObject-generic (Dnh_Object_SetTexture) - SetTexture()/GetTexture() are
//	     declared one level down, on script::PrimitiveObject, so this needs a dynamic_cast; covers
//	     Sprite2D/3D, Primitive2D/3D, SpriteList2D, ParticleList2D/3D, Trajectory3D (everything
//	     except Mesh - per-bucket textures come from the model file - and Text, which has none).
//	  3. Per-family creation + type-specific properties (source/dest rects, vertex arrays,
//	     instance lists, font properties, ...).
//****************************************************************************

// --- Tier 1: generic (any handle) ---
DNH_INTEROP_API void Dnh_Object_Delete(int32_t handle);
// Obj_IsDeleted for a drawn object: 1 once it was deleted (or never existed), else 0. Handles are never given out twice.
DNH_INTEROP_API int32_t Dnh_Object_IsDeleted(int32_t handle);
DNH_INTEROP_API void Dnh_Object_SetPosition(int32_t handle, float x, float y, float z);
DNH_INTEROP_API void Dnh_Object_SetAngle(int32_t handle, float x, float y, float z);
// Individual-axis setters, so a caller doesn't need to know/re-send the other two axes to change
// just one (SetAngle above always sets all three - there's no native-side getter to read the
// current values back for a read-modify-write).
DNH_INTEROP_API void Dnh_Object_SetAngleX(int32_t handle, float x);
DNH_INTEROP_API void Dnh_Object_SetAngleY(int32_t handle, float y);
DNH_INTEROP_API void Dnh_Object_SetAngleZ(int32_t handle, float z);
DNH_INTEROP_API void Dnh_Object_SetScale(int32_t handle, float x, float y, float z);
DNH_INTEROP_API void Dnh_Object_SetColor(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Object_SetAlpha(int32_t handle, int32_t alpha);
DNH_INTEROP_API void Dnh_Object_SetBlendMode(int32_t handle, int32_t mode); // danmakufu::BlendMode
DNH_INTEROP_API void Dnh_Object_SetZWrite(int32_t handle, int32_t enable);
DNH_INTEROP_API void Dnh_Object_SetZTest(int32_t handle, int32_t enable);
// cullMode: 0=None, 1=Clockwise, 2=CounterClockwise (danmakufu::CullMode, graphics/RenderState.hpp).
DNH_INTEROP_API void Dnh_Object_SetCullingMode(int32_t handle, int32_t cullMode);
DNH_INTEROP_API void Dnh_Object_SetRenderLayer(int32_t handle, int32_t layer, int32_t renderPriority);
// The place among the objects of the same layer and render priority: a higher order is in front, equal ones are drawn as they were
// made unless moved. The four moves are done once; the last two also put the object on the target's layer and answer 0 if there is
// no such object (or it is its own target).
DNH_INTEROP_API void Dnh_Object_SetDrawOrder(int32_t handle, double order);
DNH_INTEROP_API double Dnh_Object_GetDrawOrder(int32_t handle);
DNH_INTEROP_API void Dnh_Object_BringToFront(int32_t handle);
DNH_INTEROP_API void Dnh_Object_SendToBack(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Object_BringInFrontOf(int32_t handle, int32_t target);
DNH_INTEROP_API int32_t Dnh_Object_SendBehind(int32_t handle, int32_t target);
DNH_INTEROP_API void Dnh_Object_SetVisible(int32_t handle, int32_t visible);
// ObjRender_SetRelativeObject equivalent - relativeHandle's current world transform is composed
// under handle's own each frame (see script::DrawableObject::SetRenderState(), script/ScriptObject.cpp).
// Previously blocked on a pre-existing bug (script::DrawableObject::objRelative_ was declared
// std::weak_ptr<script::DrawableObject, false> - no such 2-template-parameter std::weak_ptr exists)
// and ScriptObjectRegistry owning objects via Box<T> (unique_ptr), which can't produce a
// weak_ptr; both fixed together (see DxObject.hpp's objRelative_ and this file's
// ScriptObjectRegistry, now Rc<T>-owned).
DNH_INTEROP_API void Dnh_Object_SetRelativeObject(int32_t handle, int32_t relativeHandle);
DNH_INTEROP_API void Dnh_Object_ResetRelativeObject(int32_t handle);

// pathUtf8 is resolved the same way every other engine asset path is - see
// ShaderManager::createFromFile (graphics/Shader.hpp). Routes through script::DrawableObject's own
// (already virtual) SetShader() - Mesh/Text override it themselves, every script::PrimitiveObject
// descendant inherits the mRenderObject->material.shader-backed one, so no dynamic_cast needed.
DNH_INTEROP_API void Dnh_Object_SetShader(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Dnh_Object_ResetShader(int32_t handle);
// Draws a render object with a material (ObjRender_SetShaderO with a shader object of its own); 1 if both exist.
DNH_INTEROP_API int32_t Dnh_Object_SetMaterial(int32_t handle, int32_t material);

// --- Tier 2: script::PrimitiveObject-generic (Sprite2D/3D, Primitive2D/3D, SpriteList2D,
// ParticleList2D/3D, Trajectory3D - not Mesh or Text) ---
DNH_INTEROP_API void Dnh_Object_SetTexture(int32_t handle, const char *pathUtf8);

// ObjRender_SetTextureFilterMin / Mag / Mip / SetTextureFilter: how a picture is sampled when it is shrunk (min), enlarged (mag) and
// between its mip levels (mip). 0 none, 1 point, 2 linear, 3 anisotropic.
DNH_INTEROP_API void Dnh_Object_SetTextureFilter(int32_t handle, int32_t minFilter, int32_t magFilter, int32_t mipFilter);
// Obj_GetType (a TypeObject: see Enums.ObjectType) and Obj_GetExistFrame (the frames the object has lived) of a drawn object.
DNH_INTEROP_API int32_t Dnh_Object_GetType(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Object_GetExistFrame(int32_t handle);

//****************************************************************************
// Render-to-texture and hidden render priorities (the old RenderToTextureA1/B1, SetInvalidRenderPriorityA1)
//****************************************************************************
// A render priority is the number of a sub-layer. The engine's own (0 to 127) are drawn in the order of their numbers; those made with
// Dnh_Layer_Define (128 and up) where they were put. A range [priorityMin, priorityMax] is everything drawn from the one to the other;
// a priorityMax of -1 is the top of what scripts draw on.

// Makes the sub-layer `id` (128 to 65535) of `layer` (0 background, 1 world, 2 stage), right above (above != 0) or below the
// sub-layer `reference`. followsCamera (world only) says whether the script's 2D camera moves what is drawn on it. The engine
// forgets these when a script starts while no other runs.
DNH_INTEROP_API void Dnh_Layer_Define(int32_t layer, int32_t id, int32_t reference, int32_t above, int32_t followsCamera);

// Hide / show render priorities [priorityMin, priorityMax] of a layer on screen (their objects still feed render-to-texture).
DNH_INTEROP_API void Dnh_SetRenderPriorityVisible(int32_t layer, int32_t priorityMin, int32_t priorityMax, int32_t visible);
DNH_INTEROP_API void Dnh_ClearRenderPriorityVisibility(); // everything visible again
