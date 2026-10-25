#pragma once

#include "DxObject.hpp"

// Exports a plain C ABI from this executable, resolved from managed script code via P/Invoke -
// see managed/Danmakufu.Host/*.cs. On Windows this is an ordinary __declspec(dllexport)
// (EXEs can export symbols the same way DLLs do; the .NET side resolves them via
// NativeLibrary.GetMainProgramHandle(), not by linking an import lib). On other platforms the
// symbol needs to be in the dynamic symbol table, which needs the executable itself linked with
// -rdynamic (see source/DnhExecutor/CMakeLists.txt) in addition to the visibility attribute here.
#if defined(_WIN32)
#define DNH_INTEROP_API extern "C" __declspec(dllexport)
#else
#define DNH_INTEROP_API extern "C" __attribute__((visibility("default")))
#endif

namespace danmakufu {
//****************************************************************************
// ScriptObjectRegistry
//	Handle table for DxScriptRenderObject instances driven directly by the .NET scripting host
//	(plan M3) - deliberately independent of the old DxScriptObjectManager/DxScript::
//	GetObjectPointerAs<T>, which stay coupled to the old script VM (GcLib/gstd/Script/*,
//	GcLib/gstd/ScriptClient.hpp/.cpp - NOT removed; still present, still relied on elsewhere for
//	gstd::value/type_data, which turn out to be load-bearing for the STG gameplay layer's
//	event-notification plumbing, not just the parser/interpreter proper - see plan M3's
//	corrected scope note) and go unused by this path entirely. DxScriptRenderObject::Render()/
//	SetRenderState() don't touch manager_/idObject_ internally (confirmed by reading GcLib/
//	DxObject.cpp), so objects can be driven directly without resurrecting any manager-
//	registration machinery.
//
//	Objects registered here are rendered automatically once per frame (renderAll(), called from
//	Application::loop() right after DotNetHost::tick()) rather than requiring an explicit
//	script-side render call - matches real Danmakufu's own "objects just draw themselves once
//	created and positioned" behavior, and mirrors this session's EnqueueSmokeTestSprite()
//	precedent (M2.3) for enqueuing during the collect pass, before FrameRenderer::render() opens
//	its render pass.
//****************************************************************************
class ScriptObjectRegistry final : public Singleton<ScriptObjectRegistry> {
  friend class Singleton;
  ScriptObjectRegistry() = default;

  // Rc<T>, not Box<T> - SetRelativeObject (below) needs to hand out a Weak<DxScriptRenderObject>
  // to another object, which requires shared ownership here. DxScriptRenderObject::Render()/
  // SetRenderState() don't depend on any particular ownership model (confirmed by reading
  // GcLib/DxObject.cpp), so this switch from the PoC's original Box<T> is purely additive.
  HashMap<int32_t, Rc<DxScriptRenderObject>> mObjects;
  int32_t mNextHandle = 1;

public:
  int32_t add(Rc<DxScriptRenderObject> obj);
  void remove(int32_t handle);
  DxScriptRenderObject *get(int32_t handle);
  // For SetRelativeObject - a weak reference another object's objRelative_ can safely outlive
  // this one being deleted (Weak<T>::lock() then just fails, matching the old VM's own
  // GetObject()-may-return-null-then-dynamic_pointer_cast-fails behavior at Func_ObjRender_
  // SetRelativeObject, GcLib/DxScript.cpp).
  Weak<DxScriptRenderObject> getWeak(int32_t handle);
  void renderAll();

  // Must run before Graphics::instance()'s GPU device is torn down - a script-created object
  // (e.g. DxScriptSpriteObject2D) owns a danmakufu::RenderObject which in turn owns GPU buffers
  // (GraphicsBuffer). Since this registry is itself a Singleton<T> destroyed at static-destruction
  // time (after main() returns, in unspecified order relative to Graphics's own static), releasing
  // those buffers that late can run after the device is already gone - a real crash this session
  // hit. Called explicitly from Application::finalize(), same pattern as AssetRegistry::shutdown().
  void clear() { mObjects.clear(); }
};
} // namespace danmakufu

//****************************************************************************
// C-ABI shim
//	Deliberately does NOT reuse GcLib/DxScript.cpp's Func_ObjXXX_* bodies - those are irreducibly
//	tied to the old VM's `value`/`script_machine*` calling convention (see plan M3's "key
//	finding"). Calls straight into the M2.1-ported DxScriptRenderObject-family methods instead -
//	nothing in this file includes or depends on GcLib/gstd/Script/* or ScriptClient.hpp.
//
//	Organized in three tiers, matching the DxObject.hpp class hierarchy:
//	  1. Generic (Dnh_Object_*) - declared on DxScriptRenderObject/DxScriptObjectBase itself, so
//	     they work on a handle of ANY concrete type via the base-class pointer + virtual dispatch.
//	  2. DxScriptPrimitiveObject-generic (Dnh_Object_SetTexture) - SetTexture()/GetTexture() are
//	     declared one level down, on DxScriptPrimitiveObject, so this needs a dynamic_cast; covers
//	     Sprite2D/3D, Primitive2D/3D, SpriteList2D, ParticleList2D/3D, Trajectory3D (everything
//	     except Mesh - per-bucket textures come from the model file - and Text, which has none).
//	  3. Per-family creation + type-specific properties (source/dest rects, vertex arrays,
//	     instance lists, font properties, ...).
//****************************************************************************

// --- Tier 1: generic (any handle) ---
DNH_INTEROP_API void Dnh_Object_Delete(int32_t handle);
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
// cullMode: 0=None, 1=Clockwise, 2=CounterClockwise (danmakufu::CullMode, Graphics/RenderState.hpp).
DNH_INTEROP_API void Dnh_Object_SetCullingMode(int32_t handle, int32_t cullMode);
DNH_INTEROP_API void Dnh_Object_SetRenderLayer(int32_t handle, int32_t layer, int32_t subLayer);
DNH_INTEROP_API void Dnh_Object_SetVisible(int32_t handle, int32_t visible);
// ObjRender_SetRelativeObject equivalent - relativeHandle's current world transform is composed
// under handle's own each frame (see DxScriptRenderObject::SetRenderState(), GcLib/DxObject.cpp).
// Previously blocked on a pre-existing bug (DxScriptRenderObject::objRelative_ was declared
// std::weak_ptr<DxScriptRenderObject, false> - no such 2-template-parameter std::weak_ptr exists)
// and ScriptObjectRegistry owning objects via Box<T> (unique_ptr), which can't produce a
// weak_ptr; both fixed together (see DxObject.hpp's objRelative_ and this file's
// ScriptObjectRegistry, now Rc<T>-owned).
DNH_INTEROP_API void Dnh_Object_SetRelativeObject(int32_t handle, int32_t relativeHandle);
DNH_INTEROP_API void Dnh_Object_ResetRelativeObject(int32_t handle);

// pathUtf8 is resolved the same way every other engine asset path is - see
// ShaderManager::createFromFile (Graphics/Shader.hpp). Routes through DxScriptRenderObject's own
// (already virtual) SetShader() - Mesh/Text override it themselves, every DxScriptPrimitiveObject
// descendant inherits the mRenderObject->material.shader-backed one, so no dynamic_cast needed.
DNH_INTEROP_API void Dnh_Object_SetShader(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Dnh_Object_ResetShader(int32_t handle);

// --- Tier 2: DxScriptPrimitiveObject-generic (Sprite2D/3D, Primitive2D/3D, SpriteList2D,
// ParticleList2D/3D, Trajectory3D - not Mesh or Text) ---
DNH_INTEROP_API void Dnh_Object_SetTexture(int32_t handle, const char *pathUtf8);

// --- Tier 3: Sprite2D (ObjSprite2D) ---
DNH_INTEROP_API int32_t Dnh_Sprite2D_Create();
DNH_INTEROP_API void Dnh_Sprite2D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite2D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite2D_SetDestCenter(int32_t handle);

// --- Tier 3: Sprite3D (ObjSprite3D) ---
DNH_INTEROP_API int32_t Dnh_Sprite3D_Create();
DNH_INTEROP_API void Dnh_Sprite3D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetSourceDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetBillboard(int32_t handle, int32_t enable);

// --- Tier 3: Primitive2D/3D (ObjPrim2D/ObjPrim3D) ---
// DxScriptPrimitiveObject (the common base of 2D/3D) declares every vertex-editing method as a
// virtual with an identical signature on both sides, so - unlike ParticleList below - these
// don't need a 2D/3D discriminator: resolving to that common base and calling through it is
// enough for virtual dispatch to reach whichever concrete override actually owns the vertex
// buffer (MeshPrimitive2D vs MeshPrimitive3D).
DNH_INTEROP_API int32_t Dnh_Primitive2D_Create();
DNH_INTEROP_API int32_t Dnh_Primitive3D_Create();
// primitiveType: 0=LineList, 1=LineStrip, 2=TriangleList, 3=TriangleStrip (danmakufu::PrimitiveType -
// no PointList/TriangleFan, see plan's "remove the triangle fan primitive type").
DNH_INTEROP_API void Dnh_Primitive_SetPrimitiveType(int32_t handle, int32_t primitiveType);
DNH_INTEROP_API void Dnh_Primitive_SetVertexCount(int32_t handle, int32_t count);
DNH_INTEROP_API void Dnh_Primitive_SetVertexPosition(int32_t handle, int32_t index, float x, float y, float z);
DNH_INTEROP_API void Dnh_Primitive_SetVertexUV(int32_t handle, int32_t index, float u, float v);
DNH_INTEROP_API void Dnh_Primitive_SetVertexColor(int32_t handle, int32_t index, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Primitive_SetVertexAlpha(int32_t handle, int32_t index, int32_t alpha);

// --- Tier 3: SpriteList2D (ObjSpriteList2D) ---
DNH_INTEROP_API int32_t Dnh_SpriteList2D_Create();
DNH_INTEROP_API void Dnh_SpriteList2D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_SpriteList2D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_SpriteList2D_SetDestCenter(int32_t handle);
DNH_INTEROP_API void Dnh_SpriteList2D_AddVertex(int32_t handle);
DNH_INTEROP_API void Dnh_SpriteList2D_CloseVertex(int32_t handle);
// ObjSpriteList2D_ClearVertexCount: drops every baked quad (call each frame before re-adding them).
DNH_INTEROP_API void Dnh_SpriteList2D_ClearVertexCount(int32_t handle);

//****************************************************************************
// Render-to-texture and hidden sub-layers (the old RenderToTextureA1/B1, SetInvalidRenderPriorityA1)
//****************************************************************************
// Render sub-layers [subMin, subMax] of `layer` (0 background, 1 world, 2 stage; hidden sub-layers included) into the
// render-target texture `target` (e.g. "__RESERVED_RENDER_TARGET__0") at the end of this frame's scripts. clear != 0
// empties the target first. World content lands inside the STG frame rectangle of the texture, as on screen.
DNH_INTEROP_API void Dnh_RenderToTexture(const char *target, int32_t layer, int32_t subMin, int32_t subMax, int32_t clear);

// Draws one object (screen coordinates, even if it is hidden) into the texture.
DNH_INTEROP_API void Dnh_RenderObjectToTexture(const char *target, int32_t objectHandle, int32_t clear);

// Hide / show sub-layers [subMin, subMax] of a layer on screen (their objects still feed render-to-texture).
DNH_INTEROP_API void Dnh_SetSubLayerVisible(int32_t layer, int32_t subMin, int32_t subMax, int32_t visible);
DNH_INTEROP_API void Dnh_ClearSubLayerVisibility(); // everything visible again

// The 3D camera (SetCameraFocusX/Y/Z, SetCameraRadius, SetCameraElevationAngle, SetCameraAzimuthAngle; angles in degrees) and
// the fog (SetFogParam / SetFogEnable). 3D objects in the World layer are drawn through this camera.
DNH_INTEROP_API void Dnh_Camera_Set(
  float focusX, float focusY, float focusZ, float radius, float elevationDegrees, float azimuthDegrees
);
DNH_INTEROP_API void Dnh_Fog_Set(int32_t enable, float start, float end, int32_t red, int32_t green, int32_t blue);

// Camera and fog back to what a stage starts with.
DNH_INTEROP_API void Dnh_ResetCameraAndFog();

// What a system scene (the end scene) decided: 0 = nothing yet, 1 = leave, 2 = play the script again.
DNH_INTEROP_API void Dnh_SetSceneResult(int32_t result);
namespace danmakufu {
int32_t sceneResult();
}

// ObjPrim_SetVertexUVT: texture coordinates in PIXELS of the current texture (divided by its size).
DNH_INTEROP_API void Dnh_Primitive_SetVertexUVT(int32_t handle, int32_t index, float u, float v);

// --- Tier 3: ParticleList2D/3D (ObjParticleList) ---
DNH_INTEROP_API int32_t Dnh_ParticleList2D_Create();
DNH_INTEROP_API int32_t Dnh_ParticleList3D_Create();
DNH_INTEROP_API void Dnh_ParticleList_SetSourceRect(int32_t handle, int32_t is3D, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_ParticleList_SetDestRect(int32_t handle, int32_t is3D, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_ParticleList_ClearInstance(int32_t handle, int32_t is3D);
// InstanceData (Graphics/Vertex.hpp): color, posEx (position + extraX), scaleEx (scale + extraY),
// angleEx (angle + extraZ, radians).
DNH_INTEROP_API void Dnh_ParticleList_AddInstance(
  int32_t handle, int32_t is3D, int32_t r, int32_t g, int32_t b, int32_t a, float x, float y, float z, float extraX,
  float sx, float sy, float sz, float extraY, float ax, float ay, float az, float extraZ
);

// --- Tier 3: Mesh (ObjMesh) ---
DNH_INTEROP_API int32_t Dnh_Mesh_Create();
DNH_INTEROP_API int32_t Dnh_Mesh_Load(int32_t handle, const char *pathUtf8); // returns 1/0

// --- Tier 3: Trajectory3D (ObjTrajectory3D) ---
DNH_INTEROP_API int32_t Dnh_Trajectory3D_Create();
DNH_INTEROP_API void Dnh_Trajectory3D_SetInitialLine(
  int32_t handle, float x1, float y1, float z1, float x2, float y2, float z2
);
DNH_INTEROP_API void Dnh_Trajectory3D_SetAlphaVariation(int32_t handle, float variation);
DNH_INTEROP_API void Dnh_Trajectory3D_SetComplementCount(int32_t handle, int32_t count);

// --- Tier 3: Text (ObjText) ---
DNH_INTEROP_API int32_t Dnh_Text_Create();
DNH_INTEROP_API void Dnh_Text_SetText(int32_t handle, const char *textUtf8);
DNH_INTEROP_API void Dnh_Text_SetFontSize(int32_t handle, int32_t size);
DNH_INTEROP_API void Dnh_Text_SetFontBold(int32_t handle, int32_t bold);
DNH_INTEROP_API void Dnh_Text_SetFontItalic(int32_t handle, int32_t italic);
DNH_INTEROP_API void Dnh_Text_SetFontUnderline(int32_t handle, int32_t underline);
DNH_INTEROP_API void Dnh_Text_SetFontColorTop(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetFontColorBottom(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetFontBorderWidth(int32_t handle, int32_t width);
DNH_INTEROP_API void Dnh_Text_SetFontBorderType(int32_t handle, int32_t type); // danmakufu::TextBorderType
DNH_INTEROP_API void Dnh_Text_SetFontBorderColor(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetMaxWidth(int32_t handle, int32_t width);
DNH_INTEROP_API void Dnh_Text_SetMaxHeight(int32_t handle, int32_t height);
DNH_INTEROP_API void Dnh_Text_SetLinePitch(int32_t handle, float pitch);
DNH_INTEROP_API void Dnh_Text_SetSidePitch(int32_t handle, float pitch);
DNH_INTEROP_API void Dnh_Text_SetFixedWidth(int32_t handle, float width);
DNH_INTEROP_API void Dnh_Text_SetHorizontalAlignment(int32_t handle, int32_t alignment); // danmakufu::TextAlignment
DNH_INTEROP_API void Dnh_Text_SetVerticalAlignment(int32_t handle, int32_t alignment);
DNH_INTEROP_API void Dnh_Text_SetPermitCamera(int32_t handle, int32_t permit);
DNH_INTEROP_API void Dnh_Text_SetSyntacticAnalysis(int32_t handle, int32_t enable);
DNH_INTEROP_API void Dnh_Text_SetVertexColor(int32_t handle, int32_t r, int32_t g, int32_t b, int32_t a);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalWidth(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalHeight(int32_t handle);
