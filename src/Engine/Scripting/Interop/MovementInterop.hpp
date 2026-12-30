#pragma once

#include "Scripting/Interop/Interop.hpp"

// Sprite animation assets (Stage/Animation.hpp): attach one to a sprite object (enemy, player, 2D sprite), then set the values its
// rules read. Attach returns 0 if the file is missing or malformed (logged) or the object is not a 2D sprite.
DNH_INTEROP_API int32_t Stg_Animation_Attach(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Stg_Animation_Detach(int32_t handle);
DNH_INTEROP_API void Stg_Animation_Set(int32_t handle, const char *name, double value);
// 1 if the object shows clip `name` now.
DNH_INTEROP_API int32_t Stg_Animation_IsPlaying(int32_t handle, const char *name);

DNH_INTEROP_API void Stg_Object_Delete(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetX(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetY(int32_t handle);
// Repositions an already-created object (teleport, homing correction, etc.) - every stage::MoveObject
// subclass's SetX/SetY override keeps its own movement-space position field in sync with this.
DNH_INTEROP_API void Stg_Object_SetX(int32_t handle, float x);
DNH_INTEROP_API void Stg_Object_SetY(int32_t handle, float y);

// Generic (any stage object handle) - same as DxScriptInterop.hpp's Dnh_Object_SetTexture
// (dynamic_cast to script::PrimitiveObject), just resolved through the stage's stage::ObjectManager
// instead of ScriptObjectRegistry.
DNH_INTEROP_API void Stg_Object_SetTexture(int32_t handle, const char *pathUtf8);
// How a stage object is drawn, the counterparts of Dnh_Object_SetAlpha/SetColor/SetVisible/SetBlendMode for the objects of the
// stage (enemies, shots, items, the player), which the Dnh_Object_* functions cannot reach: they live in the stage's own object
// manager, not in the script object registry.
DNH_INTEROP_API void Stg_Object_SetAlpha(int32_t handle, int32_t alpha);
DNH_INTEROP_API void Stg_Object_SetColor(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Stg_Object_SetVisible(int32_t handle, int32_t visible);
DNH_INTEROP_API void Stg_Object_SetScale(int32_t handle, float x, float y);
DNH_INTEROP_API void Stg_Object_SetAngleZ(int32_t handle, float degrees);
// What those set, read back: fills out with alpha, red, green, blue (0-255), scale x, scale y and the angle about Z in degrees, and
// returns 1; 0 (out untouched) when there is no such object.
DNH_INTEROP_API int32_t Stg_Object_GetLooks(int32_t handle, double *out);
DNH_INTEROP_API void Stg_Object_SetBlendMode(int32_t handle, int32_t mode); // danmakufu::BlendMode

// --- Generic movement (any stage::MoveObject handle - shots/items/enemies; Player drives its own
// movement from keyboard input instead, see stage::StageWorld::tick()) ---
// angleDegrees matches the old script API's own convention (0 = +X, increasing clockwise).
// Obj_GetType (a TypeObject: see Enums.ObjectType) and Obj_GetExistFrame (the frames the object has lived) of a stage object.
DNH_INTEROP_API int32_t Stg_Object_GetType(int32_t handle);
DNH_INTEROP_API int32_t Stg_Object_GetExistFrame(int32_t handle);
DNH_INTEROP_API void Stg_Object_SetSpeed(int32_t handle, double speed);
DNH_INTEROP_API void Stg_Object_SetDirectionAngle(int32_t handle, double angleDegrees);
DNH_INTEROP_API double Stg_Object_GetSpeed(int32_t handle);

// 1 if the handle no longer refers to a live object (deleted, never existed) - Obj_IsDeleted.
DNH_INTEROP_API int32_t Stg_Object_IsDeleted(int32_t handle);
DNH_INTEROP_API double Stg_Object_GetDirectionAngle(int32_t handle); // degrees

// ObjMove_SetDestAtFrame: moves the object to (x, y) over `frames` frames. lerpType = Math::Lerp::Type (0 = linear).
DNH_INTEROP_API void Stg_Move_SetDestAtFrame(int32_t handle, double x, double y, int32_t frames, int32_t lerpType);

// ObjMove_SetAcceleration / SetMaxSpeed / SetAngularVelocity / SetAngularAcceleration / SetAngularMaxVelocity: change the pattern the
// object moves by now (a different kind of movement is turned into the kind that has the value, keeping the motion). The angular ones
// take degrees.
DNH_INTEROP_API void Stg_Move_SetAcceleration(int32_t handle, double acceleration);
DNH_INTEROP_API void Stg_Move_SetMaxSpeed(int32_t handle, double maxSpeed);
DNH_INTEROP_API void Stg_Move_SetAngularVelocity(int32_t handle, double degrees);
DNH_INTEROP_API void Stg_Move_SetAngularAcceleration(int32_t handle, double degrees);
DNH_INTEROP_API void Stg_Move_SetAngularMaxVelocity(int32_t handle, double degrees);
// ObjMove_SetSpeedX / SetSpeedY / SetSpeedXY and GetSpeedX / GetSpeedY: the velocity along the axes.
DNH_INTEROP_API void Stg_Move_SetSpeedX(int32_t handle, double speedX);
DNH_INTEROP_API void Stg_Move_SetSpeedY(int32_t handle, double speedY);
DNH_INTEROP_API void Stg_Move_SetSpeedXY(int32_t handle, double speedX, double speedY);
DNH_INTEROP_API double Stg_Move_GetSpeedX(int32_t handle);
DNH_INTEROP_API double Stg_Move_GetSpeedY(int32_t handle);
// ObjMove_SetDestAtSpeed (go to (x, y) at this speed) and SetDestAtWeight (go to (x, y), slowing down as it gets there: `weight` is
// how quickly, `maxSpeed` the top speed).
DNH_INTEROP_API void Stg_Move_SetDestAtSpeed(int32_t handle, double x, double y, double speed);
DNH_INTEROP_API void Stg_Move_SetDestAtWeight(int32_t handle, double x, double y, double weight, double maxSpeed);
// A motion (the motion part of a bullet description, see Stg_Fire) for any stage object, in place of how it moved and of the changes
// it still had coming: the start applies now, each change that many frames from now. Returns 1, or 0 for a malformed motion (logged)
// or no object.
DNH_INTEROP_API int32_t Stg_Move_SetMotion(int32_t handle, const double *motion, int32_t count);
// ObjMove_SetProcessMovement / GetProcessMovement (false: the object does not move by itself at all).
DNH_INTEROP_API void Stg_Move_SetProcessMovement(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Move_GetProcessMovement(int32_t handle);

// ObjRender_SetShaderO / ObjShader_ResetShader on a shot or an item: the shader it is drawn with (a GLSL file following the contract of
// Graphics/shaders/sprite2d.glsl, or "builtin:<name>"). Dnh_Object_SetShader cannot do this: stage objects have handles of their own.
// Returns 1 if the shader loaded and the object took it; 0 for a score number, which is drawn together with the
// others.
DNH_INTEROP_API int32_t Stg_Object_SetShader(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Stg_Object_ResetShader(int32_t handle);
// Draws a shot, item, enemy or the player with a material (see Dnh_Material_Create); 1 if it took it (not a score number).
DNH_INTEROP_API int32_t Stg_Object_SetMaterial(int32_t handle, int32_t material);
