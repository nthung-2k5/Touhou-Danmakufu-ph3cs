#pragma once

#include "Assets/AssetManager.hpp"
#include "RenderObject.hpp"

struct aiScene;
struct aiNode;
struct aiMesh;
struct aiMaterial;

namespace danmakufu {
class AssetRegistry;

//****************************************************************************
// Mesh
//	Static-geometry 3D model asset loaded through Assimp (see Loader, Mesh.cpp) - replaces the
//	old D3D9-era MetasequoiaMesh/.mqo-only pipeline (M2.6). Breaking change, explicitly accepted
//	by the user: Metasequoia (.mqo) support is dropped in favor of whatever Assimp's importer
//	registry supports (glTF/.glb, .fbx, .obj, .dae, ...).
//
//	No skeletal/bone animation is exposed - DxScriptMeshObject's SetAnimation/anime_/time_
//	script surface is kept but is an inert no-op. This isn't a new regression: the old .mqo
//	pipeline never actually implemented animation either (MetasequoiaMesh never overrode
//	DxMesh's animation-matrix virtuals despite ObjMesh_SetAnimation existing and being callable).
//
//	Buckets hold plain CPU-side vertex/index data, not owned RenderObjects - a Mesh is a shared,
//	cached asset (like Texture), but a danmakufu::RenderObject carries per-instance
//	transform/material state that must not be shared across instances of the same file (same
//	class of bug fixed for StgItemManager's SpriteList2D in M2.4). DxScriptMeshObject::SetMesh()
//	copies each bucket into its own private MeshPrimitive3D - see Objects/DxObject.cpp.
//****************************************************************************
struct MeshBucket {
  Vec<Vertex3D> vertices;
  Vec<u16> indices;
  Rc<Texture> texture; // may be null (untextured material)
};

class Mesh final : public Asset {
public:
  class Loader;

  explicit Mesh(const String &name) : Asset{name} {}

  [[nodiscard]] const Vec<MeshBucket> &buckets() const { return mBuckets; }

private:
  Vec<MeshBucket> mBuckets;

  friend Loader;
};

class Mesh::Loader : public AssetLoader<Mesh> {
public:
  explicit Loader(const Rc<Mesh> &asset, const Rc<Stream> &stream, String sourceExtension)
      : AssetLoader{asset}, mStream{stream}, mExtension{MOVE(sourceExtension)} {}

protected:
  bool loadInBackground() override;

  bool finalizeOnMainThread() override { return true; }

  void fallback() override { DNH_LOG_ERROR("Failed to load mesh [{}]", name()); }

private:
  Rc<Stream> mStream;
  String mExtension; // no real filename once read into memory - Assimp needs this as a format hint

  void processNode(const aiScene &scene, const aiNode &node, const mat4 &parentTransform, const String &baseDirectory);
  MeshBucket buildBucket(const aiScene &scene, const aiMesh &mesh, const mat4 &transform, const String &baseDirectory);
  Rc<Texture> resolveMaterialTexture(const aiScene &scene, const aiMaterial &material, const String &baseDirectory);
};

//****************************************************************************
// MeshManager
//****************************************************************************
class MeshManager final : public AssetManager<Mesh> {
  friend class AssetRegistry;

  explicit MeshManager(tf::Executor &executor) : AssetManager{"Mesh", executor} {}

public:
  // Public so Box<MeshManager> (AssetRegistry.hpp) can destroy it via the default
  // deleter - see TextureManager's identical comment. The constructor stays private.
  ~MeshManager() override = default;

  static MeshManager &instance();

  Rc<Mesh> mesh(const String &name) const { return find(name); }

  Rc<Mesh> createFromFile(const String &path);
};
} // namespace danmakufu
