#pragma once

#include "danmakufu/assets/AssetManager.hpp"
#include "danmakufu/graphics/RenderObject.hpp"

struct aiScene;
struct aiNode;
struct aiMesh;
struct aiMaterial;

namespace danmakufu {
class AssetRegistry;
class FileManager;
class TextureManager;

//****************************************************************************
// Mesh
//	Static-geometry 3D model asset loaded through Assimp (see Loader, Mesh.cpp) - replaces the
//	old D3D9-era MetasequoiaMesh/.mqo-only pipeline. Metasequoia (.mqo) support is dropped in
//	favor of the formats the build of Assimp keeps (tools/vcpkg/ports/assimp): glTF 2/.glb, .fbx and .obj.
//
//	No skeletal/bone animation is exposed - script::MeshObject's SetAnimation/anime_/time_
//	script surface is kept but is an inert no-op. This isn't a new regression: the old .mqo
//	pipeline never actually implemented animation either (MetasequoiaMesh never overrode
//	DxMesh's animation-matrix virtuals despite ObjMesh_SetAnimation existing and being callable).
//
//	Buckets hold plain CPU-side vertex/index data, not owned RenderObjects - a Mesh is a shared,
//	cached asset (like Texture), but a danmakufu::RenderObject carries per-instance
//	transform/material state that must not be shared across instances of the same file (same
//	class of bug stage::ItemManager's SpriteList2D once had). script::MeshObject::SetMesh()
//	copies each bucket into its own private MeshPrimitive3D - see script/MeshObject.cpp.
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
  // On the main thread (it looks the managers up, which a worker must not)
  explicit Loader(const Rc<Mesh> &asset, const Rc<Stream> &stream);

  // loadInBackground() reads the model and decodes its pictures, all CPU work on files FileManager opens for any thread. The textures
  // are the texture manager's to make: a background load leaves them to it and is finished once they are.
  static constexpr bool kBackgroundSafe = true;

protected:
  bool loadInBackground() override;

  bool canFinalizeOnMainThread() override;

  bool finalizeOnMainThread() override;

  void fallback() override { DNH_LOG_ERROR("Failed to load mesh [{}]", name()); }

private:
  // A picture of the model's materials. It is decoded in the background unless it is loaded already; then `image` is empty, and
  // the texture is asked for by its name (and `stream` or the file decoded if it is gone by then).
  struct Picture {
    String name; // of the texture
    Option<DecodedImage> image;
    Rc<Stream> stream; // embedded in the model: the image file's bytes
    bool mipmap = true;
  };

  Rc<Stream> mStream;
  const FileManager &mFiles;
  TextureManager &mTextures;
  Vec<Picture> mPictures;
  Vec<Rc<Texture>> mPictureTextures; // of mPictures, once they are asked for; null: it cannot be loaded
  Vec<Option<usize>> mBucketPictures; // for each bucket its picture in mPictures, if it has one

  void processNode(const aiScene &scene, const aiNode &node, const mat4 &parentTransform, const String &baseDirectory);
  MeshBucket buildBucket(const aiScene &scene, const aiMesh &mesh, const mat4 &transform, const String &baseDirectory);
  Option<usize> materialPicture(const aiScene &scene, const aiMaterial &material, const String &baseDirectory);
  Option<Picture> readEmbedded(const aiScene &scene, Str reference, String pictureName) const;
  Option<Picture> readFile(const String &path) const;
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
  // Reads the model on a worker thread and returns at once with a mesh still in the Loading state (nullptr if the file is missing). A
  // createFromFile() of the same path meanwhile waits for it.
  Rc<Mesh> createFromFileAsync(const String &path);
};
} // namespace danmakufu
