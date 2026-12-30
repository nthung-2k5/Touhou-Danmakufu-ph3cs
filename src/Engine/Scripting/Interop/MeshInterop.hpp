#pragma once

#include "Scripting/Interop/Interop.hpp"

// Loads a model now (on this thread) and keeps it, so that the sprite that asks for it later does not stall the frame.
DNH_INTEROP_API int32_t Dnh_Mesh_Preload(const char *pathUtf8);
// Like Dnh_Mesh_Preload, but the model is read and its pictures are decoded on a worker thread. Returns 1 if the load began (or the
// model was already loaded or on its way), 0 if it has failed already (the file does not exist).
DNH_INTEROP_API int32_t Dnh_Mesh_PreloadAsync(const char *pathUtf8);
// How a load started by Dnh_Mesh_PreloadAsync stands: a PreloadState (Assets/PreloadList.hpp).
DNH_INTEROP_API int32_t Dnh_Mesh_PreloadState(const char *pathUtf8);
// Lets go of a model kept by Dnh_Mesh_Preload, Dnh_Mesh_PreloadAsync or Dnh_Mesh_Load. Meshes that show it are not affected.
DNH_INTEROP_API void Dnh_Mesh_Unload(const char *pathUtf8);

// --- Tier 3: Mesh (ObjMesh) ---
DNH_INTEROP_API int32_t Dnh_Mesh_Create();
DNH_INTEROP_API int32_t Dnh_Mesh_Load(int32_t handle, const char *pathUtf8); // returns 1/0
// ObjMesh_SetCoordinate2D: the mesh is placed in screen (frame) coordinates like a sprite - pixels, y down - instead of in the 3D world.
DNH_INTEROP_API void Dnh_Mesh_SetCoordinate2D(int32_t handle, int32_t enable);
