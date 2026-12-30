#pragma once

#include "Objects/DrawSequence.hpp"
#include "Objects/ScriptObject.hpp"
#include "Scripting/Interop/Interop.hpp"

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
//	Calls straight into the script::DrawableObject-family methods (Objects/ScriptObject.hpp).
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
// cullMode: 0=None, 1=Clockwise, 2=CounterClockwise (danmakufu::CullMode, Graphics/RenderState.hpp).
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
// under handle's own each frame (see script::DrawableObject::SetRenderState(), Objects/ScriptObject.cpp).
// Previously blocked on a pre-existing bug (script::DrawableObject::objRelative_ was declared
// std::weak_ptr<script::DrawableObject, false> - no such 2-template-parameter std::weak_ptr exists)
// and ScriptObjectRegistry owning objects via Box<T> (unique_ptr), which can't produce a
// weak_ptr; both fixed together (see DxObject.hpp's objRelative_ and this file's
// ScriptObjectRegistry, now Rc<T>-owned).
DNH_INTEROP_API void Dnh_Object_SetRelativeObject(int32_t handle, int32_t relativeHandle);
DNH_INTEROP_API void Dnh_Object_ResetRelativeObject(int32_t handle);

// pathUtf8 is resolved the same way every other engine asset path is - see
// ShaderManager::createFromFile (Graphics/Shader.hpp). Routes through script::DrawableObject's own
// (already virtual) SetShader() - Mesh/Text override it themselves, every script::PrimitiveObject
// descendant inherits the mRenderObject->material.shader-backed one, so no dynamic_cast needed.
DNH_INTEROP_API void Dnh_Object_SetShader(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Dnh_Object_ResetShader(int32_t handle);
namespace danmakufu {
// The program setShader means by `path` (a file, or "builtin:<name>" for one of the engine's own); null if it does not load
Rc<Program> objectShader(const char *pathUtf8);
}

// --- Shader programs of the script's own (ObjShader_*) ---
// A program is a GLSL file following the contract at the top of Graphics/shaders/sprite2d.glsl (or "builtin:<name>"). Dnh_Shader_Load keeps it
// alive for the script (1 = ready to use); the values below are the program's, so every object drawn with it sees them. A name the shader
// does not declare is ignored.
DNH_INTEROP_API int32_t Dnh_Shader_Load(const char *pathUtf8);
DNH_INTEROP_API void Dnh_Shader_SetFloats(const char *pathUtf8, const char *name, const float *values, int32_t count);
DNH_INTEROP_API void Dnh_Shader_SetTexture(const char *pathUtf8, const char *name, const char *texturePathUtf8);
// Lets go of every program Dnh_Shader_Load kept and every material handle (the end of a stage).
DNH_INTEROP_API void Dnh_ClearShaders();
// The current value of uniform `name` of a loaded shader file (see Dnh_Material_GetFloats); 0 if none.
DNH_INTEROP_API int32_t Dnh_Shader_GetFloats(const char *pathUtf8, const char *name, float *out, int32_t capacity);
// Back to the value the GLSL source gives it.
DNH_INTEROP_API void Dnh_Shader_Reset(const char *pathUtf8, const char *name);

// --- Materials (Godot's ShaderMaterial) ---
// A material draws with a shader (a file or "builtin:<name>", as Dnh_Object_SetShader takes) but has values of its own: any number of
// materials can share one shader, each object drawn with the values of its material. A value a material does not set is the one given
// to the shader file (Dnh_Shader_SetFloats), else the one its GLSL source initialises it with. A handle (> 0) stays valid until
// Dnh_Material_Release or the end of the stage; objects keep the material they were given either way.
DNH_INTEROP_API int32_t Dnh_Material_Create(const char *shaderPathUtf8);
// A new material with the same shader and a copy of the values (0 if `material` is not a handle).
DNH_INTEROP_API int32_t Dnh_Material_Duplicate(int32_t material);
// The numbers fill the uniform by its declared type: float/int/bool/uint, vectors, mat2-4 (column by column) and arrays of them; fewer
// numbers than it holds set its first elements only. A name the shader does not declare is ignored.
DNH_INTEROP_API void Dnh_Material_SetFloats(int32_t material, const char *name, const float *values, int32_t count);
// `uniform sampler2D name`: an image file, or the name of a render target.
DNH_INTEROP_API void Dnh_Material_SetTexture(int32_t material, const char *name, const char *texturePathUtf8);
// Back to the default (the shader file's value, else the source's).
DNH_INTEROP_API void Dnh_Material_Reset(int32_t material, const char *name);
// The numbers uniform `name` holds for this material (all its elements, as the shader sees them: ints rounded, bools 0 or 1); the
// count, 0 for a sampler or an undeclared name.
DNH_INTEROP_API int32_t Dnh_Material_GetFloats(int32_t material, const char *name, float *out, int32_t capacity);
DNH_INTEROP_API void Dnh_Material_Release(int32_t material);
// Draws a render object with a material (ObjRender_SetShaderO with a shader object of its own); 1 if both exist.
DNH_INTEROP_API int32_t Dnh_Object_SetMaterial(int32_t handle, int32_t material);
namespace danmakufu {
// The program of a material handle (null if there is none), for the stage objects' natives
Rc<Program> scriptMaterial(int32_t material);
}

// --- Tier 2: script::PrimitiveObject-generic (Sprite2D/3D, Primitive2D/3D, SpriteList2D,
// ParticleList2D/3D, Trajectory3D - not Mesh or Text) ---
DNH_INTEROP_API void Dnh_Object_SetTexture(int32_t handle, const char *pathUtf8);
// LoadTextureInLoadThread: loads a texture file now and keeps it alive until it is unloaded, so sprites that use it later find it in the cache.
DNH_INTEROP_API int32_t Dnh_Texture_Preload(const char *pathUtf8);
// Loads a model now (on this thread) and keeps it, so that the sprite that asks for it later does not stall the frame.
DNH_INTEROP_API int32_t Dnh_Mesh_Preload(const char *pathUtf8);
// Like Dnh_Mesh_Preload, but the model is read and its pictures are decoded on a worker thread. Returns 1 if the load began (or the
// model was already loaded or on its way), 0 if it has failed already (the file does not exist).
DNH_INTEROP_API int32_t Dnh_Mesh_PreloadAsync(const char *pathUtf8);
// How a load started by Dnh_Mesh_PreloadAsync stands: a PreloadState (Assets/PreloadList.hpp).
DNH_INTEROP_API int32_t Dnh_Mesh_PreloadState(const char *pathUtf8);
// Lets go of a model kept by Dnh_Mesh_Preload, Dnh_Mesh_PreloadAsync or Dnh_Mesh_Load. Meshes that show it are not affected.
DNH_INTEROP_API void Dnh_Mesh_Unload(const char *pathUtf8);
// Like Dnh_Texture_Preload, but the picture is decoded on a worker thread and uploaded to the GPU a little each frame, so the game keeps drawing meanwhile.
// Returns 1 if the load began (or the file was already loaded or on its way), 0 if it has failed already (the file does not exist).
DNH_INTEROP_API int32_t Dnh_Texture_PreloadAsync(const char *pathUtf8);
// How a load started by Dnh_Texture_PreloadAsync stands: a PreloadState (Assets/PreloadList.hpp).
DNH_INTEROP_API int32_t Dnh_Texture_PreloadState(const char *pathUtf8);
// How many pictures started by Dnh_Texture_PreloadAsync are not ready yet (a picture that failed to load counts as done).
DNH_INTEROP_API int32_t Dnh_Texture_PreloadPending();
// Lets go of a texture kept by Dnh_Texture_Preload or Dnh_Texture_PreloadAsync (it is freed once no sprite uses it).
DNH_INTEROP_API void Dnh_Texture_Unload(const char *pathUtf8);
// GetTextureWidth / GetTextureHeight: the size of a picture in pixels (out = width, height). A picture that is not loaded yet is
// loaded now. Returns 0 if it cannot be loaded, or is still on its way from Dnh_Texture_PreloadAsync.
DNH_INTEROP_API int32_t Dnh_Texture_GetSize(const char *pathUtf8, int32_t *out);
// RenderSceneToTransitionTexture: keeps the picture that is on screen now (the last frame drawn) in the texture named
// "__SCENE_TRANSITION__" (FrameRenderer::TRANSITION_TARGET), to be faded out over the next scene. Objects made before the next frame is
// drawn are not part of it.
DNH_INTEROP_API void Dnh_Graphics_CaptureTransition();
// Engine-owned freeze-until-ready transition overlay (survives stage teardown):
// HoldTransition freezes the last rendered frame at full opacity until ReleaseTransition fades it out over
// `fadeFrames` frames (<= 0 clears immediately). ClearTransition cancels any active hold/fade immediately.
// `area` is what the picture covers: 0 = the whole screen, 1 = only the stage frame as it is now. A picture already held is kept; asking for
// the whole screen then widens it, asking for the frame does not narrow it.
DNH_INTEROP_API void Dnh_Graphics_HoldTransition(int32_t area);
DNH_INTEROP_API void Dnh_Graphics_ReleaseTransition(int32_t fadeFrames);
DNH_INTEROP_API void Dnh_Graphics_ClearTransition();
// Sets the active resource ownership scope for newly created render objects and sound players (0 = Package, 1 = Stage,
// 2 = Hud).
// Returns the previous scope so callers can restore it.
DNH_INTEROP_API int32_t Dnh_World_SetScope(int32_t scope);
// The package's HUD, everything made in scope 2: shown or hidden as a whole, and removed (its objects and sounds).
DNH_INTEROP_API void Dnh_World_SetHudVisible(int32_t visible);
DNH_INTEROP_API void Dnh_World_ClearHud();

// GetScreenWidth / GetScreenHeight: the size of the picture the game draws (its render area). GetWindowedWidth / GetWindowedHeight:
// the size of the window. IsFullscreenMode, IsWindowFocused.
DNH_INTEROP_API int32_t Dnh_Graphics_GetRenderWidth();
DNH_INTEROP_API int32_t Dnh_Graphics_GetRenderHeight();
DNH_INTEROP_API int32_t Dnh_Graphics_GetWindowWidth();
DNH_INTEROP_API int32_t Dnh_Graphics_GetWindowHeight();
DNH_INTEROP_API int32_t Dnh_Graphics_IsFullscreen();
DNH_INTEROP_API int32_t Dnh_Graphics_IsWindowFocused();
// GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, since 1970. Not the same on every run: never feed it into what a replay
// has to repeat.
DNH_INTEROP_API int64_t Dnh_System_GetTimeMilliseconds();
DNH_INTEROP_API int64_t Dnh_System_GetTimeNanoseconds();

// GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (fills `out` with 2 numbers; 0, 0 if unknown).
DNH_INTEROP_API int32_t Dnh_Graphics_GetMonitorSize(int32_t *out);
// SetWindowTitle: the text on the window's title bar. SetEnableUnfocusedProcessing: keep running (1) or wait (0) while another window
// has the focus.
DNH_INTEROP_API void Dnh_Window_SetTitle(const char *titleUtf8);
DNH_INTEROP_API void Dnh_System_SetUnfocusedProcessing(int32_t enable);
// The name the game's saves go under (data/<name>/), from the folder of the script that was started: copies up to `capacity` bytes of
// it (UTF-8, no zero at the end) into out; returns how many.
DNH_INTEROP_API int32_t Dnh_System_CopyGameName(uint8_t *out, int32_t capacity);
// How many bytes argument `index` (from 0) of those after "--" on the engine's command line has; -1 if there is no such argument, -2 from
// a stage, whose replay would not know it.
DNH_INTEROP_API int32_t Dnh_System_GetArgumentLength(int32_t index);
// Copies up to `capacity` bytes of it (UTF-8, no zero at the end) into out; returns how many, 0 where there is no length.
DNH_INTEROP_API int32_t Dnh_System_CopyArgument(int32_t index, uint8_t *out, int32_t capacity);

// ---- input ----
// GetKeyState: the state (0 free, 1 push, 2 pull, 3 hold) of a keyboard key, by scancode (the USB HID usage: A is 4, Space 44, Left Ctrl
// 224 ...). What the keyboard says, not what a replay has recorded. GetMouseState: the same for a mouse button (0 left, 1 right, 2
// middle, 3 and 4 the side buttons).
DNH_INTEROP_API int32_t Dnh_Input_GetKeyState(int32_t scancode);
DNH_INTEROP_API int32_t Dnh_Input_GetMouseState(int32_t button);
// GetMouseX / GetMouseY: where the mouse is in the picture the game draws (the render area, y down; outside 0..width/height when it is
// over the letterbox or off the window). GetMouseMoveZ: the wheel's movement this frame.
DNH_INTEROP_API float Dnh_Input_GetMouseX();
DNH_INTEROP_API float Dnh_Input_GetMouseY();
DNH_INTEROP_API float Dnh_Input_GetMouseMoveZ();
// SetVirtualKeyState: makes a virtual key read as in that state (0 to 3) for the rest of this frame (what the keyboard says replaces it
// at the next frame). GetVirtualKeyMapping: fills `out` with 2 numbers, the scancode and the gamepad button the key is bound to (-1 for
// none, or for a key that does not exist). AddVirtualKey: binds a virtual key (a new one, or one of the engine's to rebind it) to a
// scancode and a gamepad button (-1 for none). AddReplayTargetVirtualKey: the key is recorded in replays and played back from them (1,
// or 0 if it already is, or all 7 places are taken). SetSkipModeKey: the key that runs the game fast while held (0: none).
DNH_INTEROP_API void Dnh_Input_SetVirtualKeyState(int32_t key, int32_t state);
DNH_INTEROP_API int32_t Dnh_Input_GetVirtualKeyMapping(int32_t key, int32_t *out);
DNH_INTEROP_API void Dnh_Input_AddVirtualKey(int32_t key, int32_t scancode, int32_t padButton);
DNH_INTEROP_API int32_t Dnh_Input_AddReplayTargetVirtualKey(int32_t key);
DNH_INTEROP_API void Dnh_Input_SetSkipModeKey(int32_t scancode);

// ObjRender_SetTextureFilterMin / Mag / Mip / SetTextureFilter: how a picture is sampled when it is shrunk (min), enlarged (mag) and
// between its mip levels (mip). 0 none, 1 point, 2 linear, 3 anisotropic.
DNH_INTEROP_API void Dnh_Object_SetTextureFilter(int32_t handle, int32_t minFilter, int32_t magFilter, int32_t mipFilter);
// Obj_GetType (a TypeObject: see Enums.ObjectType) and Obj_GetExistFrame (the frames the object has lived) of a drawn object.
DNH_INTEROP_API int32_t Dnh_Object_GetType(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Object_GetExistFrame(int32_t handle);
// ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: fills out with x, y, z, alpha, red, green, blue; returns 1, or 0 when the
// vertex does not exist.
DNH_INTEROP_API int32_t Dnh_Primitive_GetVertex(int32_t handle, int32_t index, double *out);

// --- Tier 3: Sprite2D (ObjSprite2D) ---
DNH_INTEROP_API int32_t Dnh_Sprite2D_Create();
DNH_INTEROP_API void Dnh_Sprite2D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite2D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite2D_SetDestCenter(int32_t handle);
// The rectangles a Sprite2D, Sprite3D or SpriteList2D is drawn with now: the source's x, y, width, height, then the destination's. One
// that was not set is the whole texture, and as large as the source. Returns 1, or 0 when the handle is none of these.
DNH_INTEROP_API int32_t Dnh_Sprite_GetRects(int32_t handle, double *out);

// --- Tier 3: Sprite3D (ObjSprite3D) ---
DNH_INTEROP_API int32_t Dnh_Sprite3D_Create();
DNH_INTEROP_API void Dnh_Sprite3D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetSourceDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_Sprite3D_SetBillboard(int32_t handle, int32_t enable);

// --- Tier 3: Primitive2D/3D (ObjPrim2D/ObjPrim3D) ---
// script::PrimitiveObject (the common base of 2D/3D) declares every vertex-editing method as a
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
// One attribute of a run of vertices at once, as plain numbers: attribute 0 = position (x, y, z), 1 = texture coordinates as 0..1
// fractions (u, v), 2 = colour (red, green, blue, alpha, each 0 to 255), 3 = normal (x, y, z; Primitive3D only). values holds count
// numbers, the attribute of vertex start, then of start + 1 ...; vertices past the last are left out. Returns the vertices written.
DNH_INTEROP_API int32_t Dnh_Primitive_SetVertexData(int32_t handle, int32_t attribute, int32_t start, const float *values, int32_t count);
// The same attribute read back into out (capacity numbers at most), from vertex start; returns the numbers written.
DNH_INTEROP_API int32_t Dnh_Primitive_GetVertexData(int32_t handle, int32_t attribute, int32_t start, float *out, int32_t capacity);
// The order the vertices are drawn in, each from 0. No indices (count 0) draws them in order again, as before any were set; an index
// that is not a vertex rejects the whole list (returns 0, else 1). Making the vertex count smaller than an index needs drops the list.
DNH_INTEROP_API int32_t Dnh_Primitive_SetIndices(int32_t handle, const int32_t *indices, int32_t count);
// How many indices the primitive draws (as many as its vertices while none were set).
DNH_INTEROP_API int32_t Dnh_Primitive_GetIndexCount(int32_t handle);
// The indices drawn, into out (capacity at most); returns how many were written.
DNH_INTEROP_API int32_t Dnh_Primitive_GetIndices(int32_t handle, int32_t *out, int32_t capacity);

// --- Tier 3: SpriteList2D (ObjSpriteList2D) ---
DNH_INTEROP_API int32_t Dnh_SpriteList2D_Create();
DNH_INTEROP_API void Dnh_SpriteList2D_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_SpriteList2D_SetDestRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_SpriteList2D_SetDestCenter(int32_t handle);
DNH_INTEROP_API void Dnh_SpriteList2D_AddVertex(int32_t handle);
DNH_INTEROP_API void Dnh_SpriteList2D_CloseVertex(int32_t handle);
// ObjSpriteList2D_ClearVertexCount: drops every baked quad (call each frame before re-adding them).
DNH_INTEROP_API void Dnh_SpriteList2D_ClearVertexCount(int32_t handle);
// ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in.
DNH_INTEROP_API void Dnh_SpriteList2D_SetAutoClearVertexCount(int32_t handle, int32_t enable);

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

// Render priorities [priorityMin, priorityMax] of `layer` (0 background, 1 world, 2 stage; hidden ones included) into the
// render-target texture `target` (e.g. "__RESERVED_RENDER_TARGET__0") at the end of this frame's scripts. clear != 0
// empties the target first. World content lands inside the STG frame rectangle of the texture, as on screen.
DNH_INTEROP_API void Dnh_RenderToTexture(const char *target, int32_t layer, int32_t priorityMin, int32_t priorityMax, int32_t clear);

// Draws one object (screen coordinates, even if it is hidden) into the texture.
DNH_INTEROP_API void Dnh_RenderObjectToTexture(const char *target, int32_t objectHandle, int32_t clear);

// Hide / show render priorities [priorityMin, priorityMax] of a layer on screen (their objects still feed render-to-texture).
DNH_INTEROP_API void Dnh_SetRenderPriorityVisible(int32_t layer, int32_t priorityMin, int32_t priorityMax, int32_t visible);
DNH_INTEROP_API void Dnh_ClearRenderPriorityVisibility(); // everything visible again

// CreateRenderTarget / CreateRenderTargetEx: a render target called `name`, width x height pixels (0, 0: the render size), kept
// until Dnh_Texture_Unload lets go of it. Returns 1, or 0 if a texture of that name that is no render target is in the way. A
// target that exists already keeps its size.
DNH_INTEROP_API int32_t Dnh_RenderTarget_Create(const char *name, int32_t width, int32_t height);
// ClearRenderTargetA1-A3: fills the target with a colour (0-255 each) this frame, in order with the render-to-texture requests:
// all of it, or with useRect the rectangle left, top, right, bottom (pixels from its top-left corner).
DNH_INTEROP_API void Dnh_RenderTarget_Clear(
  const char *name, int32_t red, int32_t green, int32_t blue, int32_t alpha, int32_t left, int32_t top, int32_t right,
  int32_t bottom, int32_t useRect
);

// SaveSnapShotA1-A3 / SaveRenderedTextureA1-A3, without the file: encodes texture `name` ("" for the screen as last drawn, opaque)
// - all of it, or with useRect the rectangle left, top, right, bottom - as a file of `format` (0 PNG, 1 BMP, 2 JPEG) and keeps the
// bytes for Dnh_Image_CopyEncoded. Returns how many bytes, or 0 if there is no such texture. A render target holds what was drawn
// into it by the end of the last frame. The script writes the file itself, so the file access rules apply.
DNH_INTEROP_API int32_t Dnh_Image_Encode(
  const char *name, int32_t left, int32_t top, int32_t right, int32_t bottom, int32_t useRect, int32_t format
);
// Copies up to `capacity` bytes of the last Dnh_Image_Encode into out (and forgets them); returns how many.
DNH_INTEROP_API int32_t Dnh_Image_CopyEncoded(uint8_t *out, int32_t capacity);

// The 3D camera (SetCameraFocusX/Y/Z, SetCameraRadius, SetCameraElevationAngle, SetCameraAzimuthAngle; angles in degrees) and
// the fog (SetFogParam / SetFogEnable). 3D objects in the World layer are drawn through this camera.
DNH_INTEROP_API void Dnh_Camera_Set(
  float focusX, float focusY, float focusZ, float radius, float elevationDegrees, float azimuthDegrees
);
DNH_INTEROP_API void Dnh_Fog_Set(int32_t enable, float start, float end, int32_t red, int32_t green, int32_t blue);
// SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees: they turn the camera on the spot), SetCameraMode (0 orbit round the focus, 1
// look from the focus at a point) and SetCameraPosLookAt (that point), SetCameraPerspectiveClip (the near and far planes).
DNH_INTEROP_API void Dnh_Camera_SetYaw(float degrees);
DNH_INTEROP_API void Dnh_Camera_SetPitch(float degrees);
DNH_INTEROP_API void Dnh_Camera_SetRoll(float degrees);
DNH_INTEROP_API void Dnh_Camera_SetMode(int32_t mode);
DNH_INTEROP_API void Dnh_Camera_SetLookAt(float x, float y, float z);
DNH_INTEROP_API void Dnh_Camera_SetPerspectiveClip(float nearPlane, float farPlane);
// GetCameraX/Y/Z (where the camera is), GetCameraYaw/Pitch/Roll (degrees) and the matrices (which: 0 view, 1 projection, 2 view *
// projection; 16 numbers: the engine's matrices are left-handed with a 0..1 depth, so their memory is the same as Direct3D's). Each
// fills `out` and returns 1.
DNH_INTEROP_API int32_t Dnh_Camera_GetPosition(float *out);
DNH_INTEROP_API int32_t Dnh_Camera_GetAngles(float *out);
DNH_INTEROP_API int32_t Dnh_Camera_GetMatrix(int32_t which, float *out);

// The 2D camera (Set2DCameraFocusX/Y, Set2DCameraAngleZ, Set2DCameraRatio/X/Y, Reset2DCamera): it looks at a point of the stage frame
// (the frame's own coordinates; the middle of it to begin with), turns by an angle (degrees) and scales by a ratio, and moves
// everything drawn in the frame up to the camera-focus-permit render priority (69). Get fills out with the focus x and y, the angle and the
// ratio on x and on y, and returns 1. Reset puts it back in the middle, not turned, at ratio 1.
DNH_INTEROP_API void Dnh_Camera2D_Set(float focusX, float focusY, float angleDegrees, float ratioX, float ratioY);
DNH_INTEROP_API int32_t Dnh_Camera2D_Get(float *out);
DNH_INTEROP_API void Dnh_Camera2D_Reset();
// The matrix the 2D camera makes now (16 numbers, Direct3D's layout, as for the 3D camera).
DNH_INTEROP_API int32_t Dnh_Camera2D_GetMatrix(float *out);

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
// ObjMesh_SetCoordinate2D: the mesh is placed in screen (frame) coordinates like a sprite - pixels, y down - instead of in the 3D world.
DNH_INTEROP_API void Dnh_Mesh_SetCoordinate2D(int32_t handle, int32_t enable);

// --- Tier 3: Trajectory3D (ObjTrajectory3D) ---
DNH_INTEROP_API int32_t Dnh_Trajectory3D_Create();
DNH_INTEROP_API void Dnh_Trajectory3D_SetInitialLine(
  int32_t handle, float x1, float y1, float z1, float x2, float y2, float z2
);
DNH_INTEROP_API void Dnh_Trajectory3D_SetAlphaVariation(int32_t handle, float variation);
// How many points the ribbon has recorded (the initial line's two, and one for every frame the object has lived).
DNH_INTEROP_API int32_t Dnh_Trajectory3D_GetPointCount(int32_t handle);
DNH_INTEROP_API void Dnh_Trajectory3D_SetComplementCount(int32_t handle, int32_t count);

// --- Tier 3: Text (ObjText) ---
// Loads a .ttf/.otf/.ttc font file (including from archives) and registers it under its path,
// its OpenType family names, and optional alias (empty string = none). Returns 1 on success, 0 on failure.
DNH_INTEROP_API int32_t Dnh_Font_Load(const char *pathUtf8, const char *aliasUtf8);
DNH_INTEROP_API int32_t Dnh_Text_Create();
DNH_INTEROP_API void Dnh_Text_SetText(int32_t handle, const char *textUtf8);
DNH_INTEROP_API void Dnh_Text_SetFontSize(int32_t handle, int32_t size);
// ObjText_SetFontType: the font family by name, among the installed fonts. 1 if it was found and is in use now, 0 if not (the font stays as it was).
DNH_INTEROP_API int32_t Dnh_Text_SetFontFamily(int32_t handle, const char *familyUtf8);

// A script host's messages, into the engine log. level: 0 information, 1 warning, 2 error. Safe from any thread.
DNH_INTEROP_API void Dnh_Script_Log(int32_t level, const char *messageUtf8);
// Puts a script error on the screen for a while (ScriptErrorOverlay): what failed, why and where, in a few lines. The same
// text again counts up. Safe from any thread.
DNH_INTEROP_API void Dnh_Script_ShowError(const char *textUtf8);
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
DNH_INTEROP_API void Dnh_Text_SetSyntacticAnalysis(int32_t handle, int32_t enable);
DNH_INTEROP_API void Dnh_Text_SetVertexColor(int32_t handle, int32_t r, int32_t g, int32_t b, int32_t a);
// ObjText_SetTransCenter / SetAutoTransCenter: the point the text turns and scales about (the middle of the text when auto).
DNH_INTEROP_API void Dnh_Text_SetTransCenter(int32_t handle, float x, float y);
DNH_INTEROP_API void Dnh_Text_SetAutoTransCenter(int32_t handle, int32_t enable);
// ObjText_GetTextLengthCU / CUL: how many lines the laid-out text has, and how many glyphs (code units) each has.
DNH_INTEROP_API int32_t Dnh_Text_GetLineCount(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Text_GetLineLength(int32_t handle, int32_t line);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalWidth(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalHeight(int32_t handle);
