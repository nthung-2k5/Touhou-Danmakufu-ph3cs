#pragma once

#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/interop/Interop.hpp"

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
namespace danmakufu {
// The program of a material handle (null if there is none), for the stage objects' natives
Rc<Program> scriptMaterial(int32_t material);
}
// LoadTextureInLoadThread: loads a texture file now and keeps it alive until it is unloaded, so sprites that use it later find it in the cache.
DNH_INTEROP_API int32_t Dnh_Texture_Preload(const char *pathUtf8);
// Like Dnh_Texture_Preload, but the picture is decoded on a worker thread and uploaded to the GPU a little each frame, so the game keeps drawing meanwhile.
// Returns 1 if the load began (or the file was already loaded or on its way), 0 if it has failed already (the file does not exist).
DNH_INTEROP_API int32_t Dnh_Texture_PreloadAsync(const char *pathUtf8);
// How a load started by Dnh_Texture_PreloadAsync stands: a PreloadState (assets/PreloadList.hpp).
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

// GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (fills `out` with 2 numbers; 0, 0 if unknown).
DNH_INTEROP_API int32_t Dnh_Graphics_GetMonitorSize(int32_t *out);
// SetWindowTitle: the text on the window's title bar. SetEnableUnfocusedProcessing: keep running (1) or wait (0) while another window
// has the focus.
DNH_INTEROP_API void Dnh_Window_SetTitle(const char *titleUtf8);

// Render priorities [priorityMin, priorityMax] of `layer` (0 background, 1 world, 2 stage; hidden ones included) into the
// render-target texture `target` (e.g. "__RESERVED_RENDER_TARGET__0") at the end of this frame's scripts. clear != 0
// empties the target first. World content lands inside the STG frame rectangle of the texture, as on screen.
DNH_INTEROP_API void Dnh_RenderToTexture(const char *target, int32_t layer, int32_t priorityMin, int32_t priorityMax, int32_t clear);

// Draws one object (screen coordinates, even if it is hidden) into the texture.
DNH_INTEROP_API void Dnh_RenderObjectToTexture(const char *target, int32_t objectHandle, int32_t clear);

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
