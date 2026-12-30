#pragma once

#include "danmakufu/interop/Interop.hpp"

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

// ObjPrim_SetVertexUVT: texture coordinates in PIXELS of the current texture (divided by its size).
DNH_INTEROP_API void Dnh_Primitive_SetVertexUVT(int32_t handle, int32_t index, float u, float v);

// --- Tier 3: ParticleList2D/3D (ObjParticleList) ---
DNH_INTEROP_API int32_t Dnh_ParticleList2D_Create();
DNH_INTEROP_API int32_t Dnh_ParticleList3D_Create();
DNH_INTEROP_API void Dnh_ParticleList_SetSourceRect(int32_t handle, int32_t is3D, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_ParticleList_SetDestRect(int32_t handle, int32_t is3D, float x, float y, float w, float h);
DNH_INTEROP_API void Dnh_ParticleList_ClearInstance(int32_t handle, int32_t is3D);
// InstanceData (graphics/Vertex.hpp): color, posEx (position + extraX), scaleEx (scale + extraY),
// angleEx (angle + extraZ, radians).
DNH_INTEROP_API void Dnh_ParticleList_AddInstance(
  int32_t handle, int32_t is3D, int32_t r, int32_t g, int32_t b, int32_t a, float x, float y, float z, float extraX,
  float sx, float sy, float sz, float extraY, float ax, float ay, float az, float extraZ
);

// --- Tier 3: Trajectory3D (ObjTrajectory3D) ---
DNH_INTEROP_API int32_t Dnh_Trajectory3D_Create();
DNH_INTEROP_API void Dnh_Trajectory3D_SetInitialLine(
  int32_t handle, float x1, float y1, float z1, float x2, float y2, float z2
);
DNH_INTEROP_API void Dnh_Trajectory3D_SetAlphaVariation(int32_t handle, float variation);
// How many points the ribbon has recorded (the initial line's two, and one for every frame the object has lived).
DNH_INTEROP_API int32_t Dnh_Trajectory3D_GetPointCount(int32_t handle);
DNH_INTEROP_API void Dnh_Trajectory3D_SetComplementCount(int32_t handle, int32_t count);
