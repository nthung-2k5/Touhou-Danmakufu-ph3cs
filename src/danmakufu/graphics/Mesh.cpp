#include "danmakufu/graphics/Mesh.hpp"

#include "danmakufu/utility/ScriptPath.hpp"
#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/core/Stream.hpp"
#include "danmakufu/file/FileManager.hpp"

#include <assimp/IOStream.hpp>
#include <assimp/IOSystem.hpp>
#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/mat3x3.hpp>

#include <charconv>
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
mat4 toGlm(const aiMatrix4x4 &m) {
  // Assimp matrices are row-major; glm's mat4 constructor takes columns first, so this is a
  // transposing conversion (m.a1..a4 is Assimp's first row, laid out here as glm's first column).
  return mat4{
    m.a1,
    m.b1,
    m.c1,
    m.d1,
    m.a2,
    m.b2,
    m.c2,
    m.d2,
    m.a3,
    m.b3,
    m.c3,
    m.d3,
    m.a4,
    m.b4,
    m.c4,
    m.d4,
  };
}

// Assimp reading through the engine's file system (so archives work), including the files a model refers to - a .mtl next to
// a .obj, a .bin next to a .gltf. The model itself comes from the stream the loader already holds.
class StreamIOStream final : public Assimp::IOStream {
  Rc<Stream> mStream;

public:
  explicit StreamIOStream(Rc<Stream> stream) : mStream{MOVE(stream)} {}

  size_t Read(void *buffer, const size_t size, const size_t count) override {
    return size == 0 ? 0 : mStream->read(static_cast<byte *>(buffer), size * count) / size;
  }

  size_t Write(const void *, size_t, size_t) override { return 0; }

  aiReturn Seek(const size_t offset, const aiOrigin origin) override {
    const SeekOrigin from = origin == aiOrigin_CUR ? SeekOrigin::Current
                            : origin == aiOrigin_END ? SeekOrigin::End
                                                     : SeekOrigin::Begin;
    mStream->seek(static_cast<isize>(offset), from);
    return aiReturn_SUCCESS;
  }

  size_t Tell() const override { return static_cast<size_t>(mStream->position()); }

  size_t FileSize() const override { return mStream->length(); }

  void Flush() override {}
};

class EngineIOSystem final : public Assimp::IOSystem {
  const FileManager &mFiles;
  String mMainName;
  Rc<Stream> mMainStream;

  Rc<Stream> open(const char *path) const {
    if (mMainName == path) {
      mMainStream->position(0);
      return mMainStream;
    }

    try {
      return mFiles.getFileStream(path);
    } catch (const std::exception &) {
      return nullptr;
    }
  }

public:
  EngineIOSystem(const FileManager &files, String mainName, Rc<Stream> mainStream)
      : mFiles{files}, mMainName{MOVE(mainName)}, mMainStream{MOVE(mainStream)} {}

  bool Exists(const char *path) const override { return open(path) != nullptr; }

  char getOsSeparator() const override { return '/'; }

  Assimp::IOStream *Open(const char *path, const char *mode) override {
    if (mode[0] != 'r') return nullptr;
    Rc<Stream> stream = open(path);
    return stream ? new StreamIOStream(MOVE(stream)) : nullptr;
  }

  void Close(Assimp::IOStream *stream) override { delete stream; }
};
} // namespace

//****************************************************************************
// Mesh::Loader
//****************************************************************************
Mesh::Loader::Loader(const Rc<Mesh> &asset, const Rc<Stream> &stream)
    : AssetLoader{asset}, mStream{stream}, mFiles{engine().files()}, mTextures{TextureManager::instance()} {}

bool Mesh::Loader::loadInBackground() {
  Assimp::Importer importer;
  importer.SetIOHandler(new EngineIOSystem(mFiles, name(), mStream));

  // ConvertToLeftHanded matches the old .mqo pipeline's manual Z-negation (D3D9's left-handed
  // convention) - implies FlipWindingOrder and FlipUVs. Triangulate/JoinIdenticalVertices are
  // required since RenderMesh only ever draws indexed triangle lists; GenSmoothNormals only
  // fills in meshes that don't already have normals.
  constexpr unsigned flags = aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_GenSmoothNormals |
                             aiProcess_ImproveCacheLocality | aiProcess_ValidateDataStructure |
                             aiProcess_ConvertToLeftHanded;

  const aiScene *scene = importer.ReadFile(name().c_str(), flags);
  if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
    DNH_LOG_ERROR("Mesh: Assimp failed to import [{}]: {}", name(), importer.GetErrorString());
    return false;
  }

  const String baseDirectory{PathProperty::GetFileDirectory(name())};
  processNode(*scene, *scene->mRootNode, mat4{1.f}, baseDirectory);

  if (asset().mBuckets.empty()) {
    DNH_LOG_ERROR("Mesh: No renderable geometry found in [{}]", name());
    return false;
  }

  return true;
}

void Mesh::Loader::processNode(
  const aiScene &scene, const aiNode &node, const mat4 &parentTransform, const String &baseDirectory
) {
  const mat4 worldTransform = parentTransform * toGlm(node.mTransformation);

  for (unsigned i = 0; i < node.mNumMeshes; ++i) {
    const aiMesh &mesh = *scene.mMeshes[node.mMeshes[i]];
    if (mesh.mNumVertices == 0 || mesh.mNumFaces == 0) continue;

    asset().mBuckets.push_back(buildBucket(scene, mesh, worldTransform, baseDirectory));
  }

  for (unsigned i = 0; i < node.mNumChildren; ++i) {
    processNode(scene, *node.mChildren[i], worldTransform, baseDirectory);
  }
}

MeshBucket Mesh::Loader::buildBucket(
  const aiScene &scene, const aiMesh &mesh, const mat4 &transform, const String &baseDirectory
) {
  MeshBucket bucket;
  mBucketPictures.emplace_back();

  const mat3 normalMatrix = glm::inverseTranspose(mat3{transform});

  bucket.vertices.reserve(mesh.mNumVertices);
  for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
    const aiVector3D &p = mesh.mVertices[i];
    const auto worldPos = vec3{transform * vec4{p.x, p.y, p.z, 1.f}};

    vec3 normal{0.f, 0.f, 1.f};
    if (mesh.HasNormals()) {
      const aiVector3D &n = mesh.mNormals[i];
      normal = glm::normalize(normalMatrix * vec3{n.x, n.y, n.z});
    }

    vec2 uv{0.f, 0.f};
    if (mesh.HasTextureCoords(0)) {
      const aiVector3D &t = mesh.mTextureCoords[0][i];
      uv = vec2{t.x, t.y};
    }

    u8color4 color(255, 255, 255, 255);
    if (mesh.HasVertexColors(0)) {
      const aiColor4D &c = mesh.mColors[0][i];
      color = u8color4(
        static_cast<u8>(std::clamp(c.r, 0.f, 1.f) * 255.f),
        static_cast<u8>(std::clamp(c.g, 0.f, 1.f) * 255.f),
        static_cast<u8>(std::clamp(c.b, 0.f, 1.f) * 255.f),
        static_cast<u8>(std::clamp(c.a, 0.f, 1.f) * 255.f)
      );
    }

    bucket.vertices.push_back(Vertex3D{.position = worldPos, .color = color, .texCoord = uv, .normal = normal});
  }

  bucket.indices.reserve(static_cast<size_t>(mesh.mNumFaces) * 3);
  for (unsigned i = 0; i < mesh.mNumFaces; ++i) {
    const aiFace &face = mesh.mFaces[i];
    if (face.mNumIndices != 3) continue; // aiProcess_Triangulate guarantees this; defensive skip otherwise
    for (unsigned j = 0; j < 3; ++j) {
      bucket.indices.push_back(static_cast<u16>(std::min<unsigned>(face.mIndices[j], 65535U)));
    }
  }

  if (mesh.mMaterialIndex < scene.mNumMaterials) {
    mBucketPictures.back() = materialPicture(scene, *scene.mMaterials[mesh.mMaterialIndex], baseDirectory);
  }

  return bucket;
}

Option<usize>
Mesh::Loader::materialPicture(const aiScene &scene, const aiMaterial &material, const String &baseDirectory) {
  aiString texPath;
  const bool hasTexture = material.GetTexture(aiTextureType_BASE_COLOR, 0, &texPath) == aiReturn_SUCCESS ||
                          material.GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == aiReturn_SUCCESS;
  if (!hasTexture || texPath.length == 0) return None;

  // Embedded texture ("*N" indexes scene.mTextures) - common for glTF/.glb/.fbx exports that
  // pack images into the model file itself instead of referencing an external file.
  const Str rawPath{texPath.C_Str()};
  const bool embedded = rawPath.starts_with('*');

  String pictureName;
  if (embedded) {
    pictureName = std::format("{}#{}", name(), rawPath.substr(1));
  } else {
    // External file, referenced relative to the mesh file's own directory.
    String relativePath = PathProperty::ReplaceYenToSlash(String{rawPath});
    if (relativePath.find(':') != String::npos || relativePath.starts_with('/')) {
      // Some exporters bake an absolute/drive-rooted path in; sanitize() would reject that anyway,
      // so fall back to just the filename, resolved relative to the mesh's own directory.
      relativePath = PathProperty::GetFileName(relativePath);
    }

    const Option<String> path = Path::sanitize(PathProperty::GetUnique(baseDirectory + relativePath));
    if (!path) {
      DNH_LOG_ERROR("Mesh: Invalid texture path [{}] in [{}]", rawPath, name());
      return None;
    }
    pictureName = *path;
  }

  // Materials often share a picture
  if (const auto it = ranges::find(mPictures, pictureName, &Picture::name); it != mPictures.end()) {
    return static_cast<usize>(it - mPictures.begin());
  }

  Option<Picture> picture = embedded ? readEmbedded(scene, rawPath.substr(1), pictureName) : readFile(pictureName);
  if (!picture) return None;
  mPictures.push_back(MOVE(*picture));
  return mPictures.size() - 1;
}

Option<Mesh::Loader::Picture>
Mesh::Loader::readEmbedded(const aiScene &scene, const Str reference, String pictureName) const {
  int index;
  if (auto [ptr, ec] = std::from_chars(reference.data(), reference.data() + reference.size(), index);
      ec != std::errc{} || index < 0 || static_cast<unsigned>(index) >= scene.mNumTextures)
    return None;

  const aiTexture &embedded = *scene.mTextures[index];
  Picture picture{.name = MOVE(pictureName), .image = None, .stream = nullptr};

  if (embedded.mHeight == 0) {
    // Compressed image data (PNG/JPG/...); mWidth holds the byte length in this case.
    const auto *bytes = reinterpret_cast<const byte *>(embedded.pcData);
    picture.stream = std::make_shared<MemoryStream>(Vec<byte>(bytes, bytes + embedded.mWidth));
    if (mTextures.has(picture.name)) return picture;

    picture.image = decodeImage(*picture.stream, picture.name);
    if (!picture.image) return None;
    return picture;
  }

  // Uncompressed texel array.
  const size_t texels = static_cast<size_t>(embedded.mWidth) * embedded.mHeight;
  DecodedImage image{.width = embedded.mWidth, .height = embedded.mHeight, .pixels = PixelBuffer{texels * 4}};
  byte *to = image.pixels.data();
  for (size_t i = 0; i < texels; ++i) {
    const auto &[b, g, r, a] = embedded.pcData[i];
    for (const u8 channel : {r, g, b, a})
      *to++ = static_cast<byte>(channel);
  }
  picture.image = MOVE(image);
  picture.mipmap = false;
  return picture;
}

Option<Mesh::Loader::Picture> Mesh::Loader::readFile(const String &path) const {
  Picture picture{.name = path, .image = None, .stream = nullptr};
  if (mTextures.has(path)) return picture;

  const Rc<Stream> stream = mFiles.getFileStream(path); // (it logs a missing file)
  if (!stream) return None;
  picture.image = decodeImage(*stream, path);
  if (!picture.image) return None;
  return picture;
}

bool Mesh::Loader::canFinalizeOnMainThread() {
  if (mPictureTextures.size() != mPictures.size()) {
    for (Picture &picture : mPictures) {
      mPictureTextures.push_back(
        picture.image    ? mTextures.createFromImageAsync(picture.name, MOVE(*picture.image), picture.mipmap)
        : picture.stream ? mTextures.createFromStreamAsync(picture.name, picture.stream, true)
                         : mTextures.createFromFileAsync(picture.name, true)
      );
    }
  }
  return ranges::all_of(mPictureTextures, [](const Rc<Texture> &texture) {
    return !texture || texture->state() == AssetState::Ready || texture->state() == AssetState::Error;
  });
}

bool Mesh::Loader::finalizeOnMainThread() {
  if (mPictureTextures.size() == mPictures.size()) {
    // Asked for in the background; if the model is needed right now, they are not all there yet
    for (const Rc<Texture> &texture : mPictureTextures) {
      if (texture) mTextures.finish(texture);
    }
  } else {
    for (Picture &picture : mPictures) {
      mPictureTextures.push_back(
        picture.image    ? mTextures.createFromImage(picture.name, MOVE(*picture.image), picture.mipmap)
        : picture.stream ? mTextures.createFromStream(picture.name, picture.stream, true)
                         : mTextures.createFromFile(picture.name, true)
      );
    }
  }

  for (usize i = 0; i < asset().mBuckets.size(); ++i) {
    const Option<usize> picture = mBucketPictures[i];
    // A model is drawn without a picture that cannot be loaded
    if (picture && mPictureTextures[*picture] && mPictureTextures[*picture]->state() == AssetState::Ready) {
      asset().mBuckets[i].texture = mPictureTextures[*picture];
    }
  }
  return true;
}

//****************************************************************************
// MeshManager
//****************************************************************************
MeshManager &MeshManager::instance() { return engine().graphics().assets().meshes(); }

Rc<Mesh> MeshManager::createFromFile(const String &path) {
  return getOrCreateFromFile<Mesh::Loader>(path);
}

Rc<Mesh> MeshManager::createFromFileAsync(const String &path) { return getOrCreateFromFileAsync<Mesh::Loader>(path); }
