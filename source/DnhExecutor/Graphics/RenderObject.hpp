#pragma once

#include "Shader.hpp"
#include "Texture.hpp"

#include <globjects/VertexArray.h>

namespace danmakufu {

class DxScriptRenderObject;

struct Transform {
  vec3 position{0.f};
  vec3 angle{0.f};
  vec3 scale{1.f};
  Rc<mat4> relativeMatrix;

  bool disableMatrixTransform = false;
};

struct Material {
  Rc<Texture> texture;
  Weak<Texture> renderTarget;
  Rc<Program> shader;
};

//****************************************************************************
// RenderObject
//	Base class for ObjRender
//****************************************************************************
class RenderObject {
protected:
  DxScriptRenderObject *mParent = nullptr;

  Box<globjects::VertexArray> mVAO = globjects::VertexArray::create();
  Box<globjects::Buffer> mVBO = globjects::Buffer::create();
public:
  Transform transform;
  Material material;

  RenderObject() = default;
  virtual ~RenderObject() = default;

  virtual void render() = 0;

  virtual void copy(const RenderObject *src) {
    if (!src) return;
    this->transform = src->transform;
    this->material = src->material;
    this->mParent = src->mParent;
  }

  virtual void calculateWeightCenter() {}

  void setParentReference(DxScriptRenderObject *obj) { mParent = obj; }
};

// class RenderObject {
// protected:
//   DxScriptRenderObject *dxObjParent_;
//
//   DirectionalLightingState mLight;
//
//   Rc<Texture> mTexture;
//   Weak<Texture> renderTarget_;
//
//   Vector3 mPosition;
//   Vector3 mAngle;
//   Vector3 mScale;
//   Rc<mat4> mRelativeMatrix;
//   Rc<Shader> mShader;
//
//   bool bCoordinate2D_;
//   bool disableMatrixTransform_;
//   bool bVertexShaderMode_;
//   bool flgUseVertexBufferMode_;
//
// public:
//   RenderObject();
//   virtual ~RenderObject();
//
//   virtual void Copy(RenderObject *src);
//
//   virtual void Render() = 0;
//
//   virtual void CalculateWeightCenter() {}
//
//   vec3 GetWeightCenter() { return posWeightCenter_; }
//
//   void SetTexture(Rc<Texture> texture) { mTexture = texture; }
//
//   Rc<Texture> GetTexture() { return mTexture; }
//
//   void SetRenderTarget(Rc<Texture> texture) { renderTarget_ = texture; }
//
//   void SetRelativeMatrix(Rc<mat4> &mat) { mRelativeMatrix = mat; }
//
//   static mat4 CreateWorldMatrix(const vec3 &position, const vec3 &scale, const vec2
//   &angleX,
//                                       const vec2 &angleY, const vec2 &angleZ,
//                                       const mat4 *matRelative, bool bCoordinate2D = false);
//   static mat4 CreateWorldMatrix(const vec3 &position, const vec3 &scale, const vec3
//   &angle,
//                                       const mat4 *matRelative, bool bCoordinate2D = false);
//   static mat4 CreateWorldMatrixSprite3D(const vec3 &position, const vec3 &scale,
//                                               const vec2 &angleX, const vec2 &angleY,
//                                               const vec2 &angleZ, const mat4 *matRelative,
//                                               bool bBillboard = false);
//   static mat4 CreateWorldMatrix2D(const vec3 &position, const vec3 &scale,
//                                         const vec2 &angleX, const vec2 &angleY, const vec2
//                                         &angleZ, const mat4 *matCamera);
//   static mat4 CreateWorldMatrixText2D(const vec2 &centerPosition, const vec3 &scale,
//                                             const vec2 &angleX, const vec2 &angleY,
//                                             const vec2 &angleZ, const vec2 &objectPosition,
//                                             const vec2 &biasPosition, const mat4 *matCamera);
//   static void SetCoordinate2dDeviceMatrix();
//
//   void SetDxObjectReference(DxScriptRenderObject *obj) { dxObjParent_ = obj; }
//
//   void SetPosition(const vec3 &pos) { SetPosition(pos.x, pos.y, pos.z); }
//
//   void SetPosition(float x, float y, float z);
//   void SetX(float x);
//   void SetY(float y);
//   void SetZ(float z);
//
//   void SetAngle(const vec3 &angle) { mAngle = angle; }
//
//   void SetAngleXYZ(float angx = 0.0f, float angy = 0.0f, float angz = 0.0f) {
//     mAngle.x = angx;
//     mAngle.y = angy;
//     mAngle.z = angz;
//   }
//
//   void SetScale(const vec3 &scale) { SetScaleXYZ(scale.x, scale.y, scale.z); }
//
//   void SetScaleXYZ(float sx = 1.0f, float sy = 1.0f, float sz = 1.0f);
//
//   bool IsCoordinate2D() { return bCoordinate2D_; }
//
//   void SetCoordinate2D(bool b) { bCoordinate2D_ = b; }
//
//   void SetDisableMatrixTransformation(bool b) { disableMatrixTransform_ = b; }
//
//   void SetVertexShaderRendering(bool b) { bVertexShaderMode_ = b; }
//
//   DirectionalLightingState *GetLighting() { return &mLight; }
//
//   Rc<Shader> GetShader() { return mShader; }
//
//   void SetShader(Rc<Shader> shader) { mShader = shader; }
// };

//****************************************************************************
// RenderObjectPrimitive
//	ObjRender with vertices
//****************************************************************************
template <typename TVertex> class RenderMesh : public RenderObject {
  GLenum mPrimitiveType = GL_TRIANGLES;

protected:
  Vec<TVertex> mVertices;
  Vec<uint16_t> mIndices;

public:
  void copy(const RenderObject *src) override {
    RenderObject::copy(src);
    if (const auto *meshSrc = dynamic_cast<const RenderMesh *>(src)) {
      mPrimitiveType = meshSrc->primitiveType;
      mVertices = meshSrc->vertices;
      mIndices = meshSrc->indices;
    }
  }

  void render() override = 0;

  virtual void render(const mat4 &matTransform) { /* ... */ }

  PROPERTY(primitiveType, mPrimitiveType)

  void setVertexCount(size_t count) {
    count = std::min(count, static_cast<size_t>(65536U));
    mVertices.resize(count);
  }

  size_t getVertexCount() const { return mVertices.size(); }

  TVertex *getVertex(size_t index) { return index < mVertices.size() ? &mVertices[index] : nullptr; }

  void setVertexIndices(const Vec<uint16_t> &newIndices) { mIndices = newIndices; }
};

// Typedefs to replace the old LX, TLX, and NX classes entirely:
using MeshTlx = RenderMesh<VertexTlx>;
using MeshLx = RenderMesh<VertexLx>;
using MeshNx = RenderMesh<VertexNx>;

// class RenderObjectPrimitive : public RenderObject {
// protected:
//   D3DPRIMITIVETYPE typePrimitive_;
//
//   size_t strideVertexStreamZero_;       // byte size per vertex data
//   Vec<byte> vertex_;            // vertex data
//   Vec<uint16_t> vertexIndices_; // Index data
//
// public:
//   RenderObjectPrimitive();
//   virtual ~RenderObjectPrimitive();
//
//   virtual void Copy(RenderObject *src);
//
//   virtual void Render() = 0;
//
//   size_t GetPrimitiveCount();
//
//   size_t GetPrimitiveCount(size_t count) { return GetPrimitiveCount(typePrimitive_, count); }
//
//   static size_t GetPrimitiveCount(D3DPRIMITIVETYPE typePrim, size_t count);
//
//   void SetPrimitiveType(D3DPRIMITIVETYPE type) { typePrimitive_ = type; }
//
//   D3DPRIMITIVETYPE GetPrimitiveType() { return typePrimitive_; }
//
//   virtual void SetVertexCount(size_t count) {
//     count = std::min(count, 65536U);
//     vertex_.resize(count * strideVertexStreamZero_);
//     ZeroMemory(vertex_.data(), vertex_.size());
//   }
//
//   virtual size_t GetVertexCount() { return vertex_.size() / strideVertexStreamZero_; }
//
//   void SetVertexIndices(const Vec<uint16_t> &indices) { vertexIndices_ = indices; }
// };

//****************************************************************************
// RenderObject2D
//	2D render object
//****************************************************************************
class RenderObject2D : public RenderObjectPrimitive {
protected:
  bool mCameraSensitive;
  Vec<byte> mVertexCopy;

public:
  RenderObject2D();
  virtual ~RenderObject2D();

  virtual void Copy(RenderObject *src);

  virtual void Render();
  virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ);
  virtual void Render(const mat4 &matTransform);

  virtual void SetVertexCount(size_t count);

  Vertex2D &vertex(size_t index);
  void vertex(size_t index, const Vertex2D &vertex);
  void vertexPosition(size_t index, float x, float y, float z = 1.0f, float w = 1.0f);
  void vertexUV(size_t index, float u, float v);
  void vertexColor(size_t index, Color4ub color);
  void vertexColorARGB(size_t index, int a, int r, int g, int b);
  void vertexAlpha(size_t index, int alpha);
  void SetVertexColorRGB(size_t index, int r, int g, int b);
  void SetVertexColorRGB(size_t index, Color3ub rgb);
  Color4ub vertexColor(size_t index);
  void SetColorRGB(Color3ub color);
  void alpha(int alpha);

  bool isAffectedByCamera() const { return mCameraSensitive; }

  void isAffectedByCamera(const bool value) { mCameraSensitive = value; }
};

//****************************************************************************
// RenderObject3D
//	3D render object
//****************************************************************************
class RenderObject3D : public RenderObjectPrimitive {
public:
  RenderObject3D();
  virtual ~RenderObject3D();

  virtual void Render();
  virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ);
  virtual void Render(const mat4 &matTransform);

  virtual void SetVertexCount(size_t count);

  VERTEX_LX *GetVertex(size_t index);
  void SetVertex(size_t index, const VERTEX_LX &vertex);
  void SetVertexPosition(size_t index, float x, float y, float z);
  void SetVertexUV(size_t index, float u, float v);
  void SetVertexColor(size_t index, u8color4 color);
  void SetVertexColorARGB(size_t index, int a, int r, int g, int b);
  void SetVertexAlpha(size_t index, int alpha);
  void SetVertexColorRGB(size_t index, int r, int g, int b);
  void SetVertexColorRGB(size_t index, u8color4 rgb);
  u8color4 GetVertexColor(size_t index);
  void SetColorRGB(u8color4 color);
  void SetAlpha(int alpha);
};

//****************************************************************************
// RenderObjectNX
//	3D render object with vertex normal data
//	For meshes
//****************************************************************************
class RenderObjectNX : public RenderObjectPrimitive {
protected:
  u8color4 color_;

  IDirect3DVertexBuffer9 *pVertexBuffer_;
  // IDirect3DIndexBuffer9* pIndexBuffer_;
  size_t vertexBufferSize_;
  // size_t indexBufferSize_;

public:
  RenderObjectNX();
  virtual ~RenderObjectNX();

  virtual void Copy(RenderObject *src);

  virtual void Render();
  virtual void Render(mat4 *matTransform);

  VERTEX_NX *GetVertex(size_t index);
  void SetVertex(size_t index, const VERTEX_NX &vertex);
  void SetVertexPosition(size_t index, float x, float y, float z);
  void SetVertexUV(size_t index, float u, float v);
  void SetVertexNormal(size_t index, float x, float y, float z);

  void SetColor(u8color4 color) { color_ = color; }
};

//****************************************************************************
// Sprite2D
//	RenderObject2D with pre-defined 4-vertex layout
//****************************************************************************
class Sprite2D : public RenderObject {
  Array<Vertex2D, 4> mVertices; // Top-left, top-right, bottom-left, bottom-right (Z pattern)
  irect mSourceRect;
  rect mDestinationRect;
  bool mCameraSensitive{false};

public:
  Sprite2D();

  void render() override;
  void copy(const RenderObject *src) override;

  void sourceRect(irect sourceRect);
  GETTER(destinationRect, mDestinationRect)
  void destinationRect(rect destRect);
  void destinationCenter();

  void vertex(irect source, rect destRect, u8color4 color = {255, 255, 255, 255});

  PROPERTY(isAffectedByCamera, mCameraSensitive)
};

struct Material3D : Material {
  // TODO: local fog and lighting, or global?
  // LightData light;
  // FogData fog;
};

class Sprite3D : public RenderObject {
  Array<Vertex3D, 4> mVertices;
  bool mBillboardMode{false};
  irect mSourceRect;
  rect mDestinationRect;
  Option<mat4> mRelativeMatrix;

public:
  Sprite3D();

  void render() override;
  void render(Magnum::Rad angleX, Magnum::Rad angleY, Magnum::Rad angleZ);
  void copy(const RenderObject *src) override;

  void setSourceRect(irect sourceRect);
  void setDestinationRect(rect dstRect);
  void setSourceDestRect(rect srcDestRect);
  void vertex(irect sourceRect, rect destRect, u8color4 color = {255, 255, 255, 255});
  void vertex(rect srcDestRect, u8color4 color = {255, 255, 255, 255});

  void billboardMode(const bool enable) { mBillboardMode = enable; }
};

//****************************************************************************
// SpriteList2D
//	Render list of 2D sprites
//****************************************************************************
class SpriteList2D : public RenderObject {
  Vec<Vertex2D> vertices;
  Vec<u16> indices;

  size_t countRenderIndex = 0;
  size_t countRenderIndexPrev = 0;
  size_t countRenderVertex = 0;
  size_t countRenderVertexPrev = 0;

  irect sourceRect;
  rect destRect;
  u8color4 currentColor{255, 255, 255, 255};

  Box<globjects::VertexArray> mVAO;
  Box<globjects::Buffer> mVBO;
  Box<globjects::Buffer> mEBO;

  size_t maxSprites = 0;
  size_t currentSpriteCount = 0;

  bool closeVertexList = false;
  bool autoClearVertexList = false;

  void addQuadVertices(const Array<Vertex2D, 4> &verts);

public:
  // We pre-allocate GPU memory for a maximum number of sprites to avoid resizing VRAM mid-game
  explicit SpriteList2D(size_t maxSprites = 10000);

  void render() override;
  void render(Magnum::Rad angleX, Magnum::Rad angleY, Magnum::Rad angleZ);

  // List Management
  void clear();
  void addSprite(vec3 localPosition, float localAngleZ = 0.0f, vec3 localScale = vec3{1.f});

  // State Setters (affects subsequent addSprite calls)
  void setSourceRect(const irect rcSrc) { sourceRect = rcSrc; }
  void setDestinationRect(const rect rcDest) { destRect = rcDest; }
  void setDestinationCenter();
  void setColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);

  size_t getRenderedVertexCount() const { return std::min(countRenderIndex, indices.size()); }

  void clearVertexCount() {
    countRenderIndex = 0;
    countRenderVertex = 0;
    closeVertexList = false;
  }

  void cleanUp();
  void addVertex();
  void addVertex(const vec2 &angX, const vec2 &angY, const vec2 &angZ);

  void setSourceRect(const DxRect<int> &srcRect) { sourceRect = srcRect; }

  void setDestinationRect(const DxRect<double> &dstRect) { destRect = dstRect; }

  u8color4 getColor() const { return currentColor; }

  void setColor(const u8color4 color) { currentColor = color; }

  void closeVertex();

  void setAutoClearVertex(const bool clear) { autoClearVertexList = clear; }
};

// class SpriteList2D : public RenderObject2D {
//   size_t countRenderIndex_;
//   size_t countRenderIndexPrev_;
//   size_t countRenderVertex_;
//   size_t countRenderVertexPrev_;
//
//   DxRect<int> rcSrc_;
//   DxRect<double> rcDest_;
//
//   u8color4 color_;
//
//   bool bCloseVertexList_;
//   bool autoClearVertexList_;
//
//   void _AddVertex(VERTEX_TLX (&verts)[4]);
//
// public:
//   SpriteList2D();
//
//   virtual void Copy(RenderObject *src);
//
//   virtual size_t GetVertexCount() { return GetVertexCount(countRenderIndex_); }
//
//   virtual size_t GetVertexCount(size_t count) { return std::min(count, vertexIndices_.size()); }
//
//   virtual void Render();
//   virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ);
//
//   void ClearVertexCount() {
//     countRenderIndex_ = 0;
//     countRenderVertex_ = 0;
//     bCloseVertexList_ = false;
//   }
//
//   void CleanUp();
//
//   void AddVertex();
//   void AddVertex(const vec2 &angX, const vec2 &angY, const vec2 &angZ);
//
//   void SetSourceRect(const DxRect<int> &rcSrc) { rcSrc_ = rcSrc; }
//
//   void SetDestinationRect(const DxRect<double> &rcDest) { rcDest_ = rcDest; }
//
//   void SetDestinationCenter();
//
//   u8color4 GetColor() { return color_; }
//
//   void SetColor(u8color4 color);
//   void CloseVertex();
//
//   void SetAutoClearVertex(bool clear) { autoClearVertexList_ = clear; }
// };

//****************************************************************************
// Sprite3D
//	RenderObject3D with pre-defined 4-vertex layout
//****************************************************************************
// class Sprite3D : public RenderObject3D {
// protected:
//   bool bBillboard_;
//
// public:
//   Sprite3D();
//   ~Sprite3D();
//
//   virtual void Copy(RenderObject *src);
//
//   virtual void Render();
//   virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ);
//
//   void SetSourceRect(const DxRect<int> &rcSrc);
//   void SetDestinationRect(const DxRect<double> &rcDest);
//   void SetVertex(const DxRect<int> &rcSrc, const DxRect<double> &rcDest,
//                  u8color4 color = u8color4_ARGB(255, 255, 255, 255));
//   void SetSourceDestRect(const DxRect<double> &rcSrc);
//   void SetVertex(const DxRect<double> &rcSrcDst, u8color4 color = u8color4_ARGB(255, 255, 255, 255));
//
//   void SetBillboardEnable(bool bEnable) { bBillboard_ = bEnable; }
// };

//****************************************************************************
// TrajectoryObject3D
//	Fuck?
//****************************************************************************
class TrajectoryObject3D : public RenderObject3D {
  struct Data {
    int alpha;
    vec3 pos1;
    vec3 pos2;
  };

protected:
  u8color4 color_;
  int diffAlpha_;
  int countComplement_;

  Data dataInit_;
  Data dataLast1_;
  Data dataLast2_;
  std::list<Data> listData_;

  virtual mat4 _CreateWorldTransformMatrix();

public:
  TrajectoryObject3D();
  ~TrajectoryObject3D();

  virtual void Copy(RenderObject *src);

  virtual void Work();
  virtual void Render();
  virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ);

  void SetInitialLine(const vec3 &pos1, const vec3 &pos2) {
    dataInit_.pos1 = pos1;
    dataInit_.pos2 = pos2;
  }

  void AddPoint(const mat4 &mat);

  void SetAlphaVariation(int diff) { diffAlpha_ = diff; }

  void SetComplementCount(int count) { countComplement_ = count; }

  void SetColor(u8color4 color) { color_ = color; }
};

//****************************************************************************
// ParticleRendererBase
//	Base class for instanced render objects
//****************************************************************************
class ParticleRendererBase {
protected:
  size_t countInstance_;
  size_t countInstancePrev_;
  Vec<VERTEX_INSTANCE> instanceData_;

  u8color4 instColor_;
  vec3 instPosition_;
  vec3 instScale_;
  vec3 instAngle_;
  vec3 instUserData_;

public:
  ParticleRendererBase();
  virtual ~ParticleRendererBase();

  void CopyParticle(ParticleRendererBase *src);

  void AddInstance();
  void ClearInstance();

  void SetInstanceColor(u8color4 color) { instColor_ = color; }

  void SetInstanceColorRGB(int r, int g, int b);
  void SetInstanceColorRGB(u8color4 color);
  void SetInstanceAlpha(int alpha);

  void SetInstancePosition(float x, float y, float z) { SetInstancePosition(vec3(x, y, z)); }

  void SetInstancePosition(const vec3 &pos);

  void SetInstanceScaleSingle(size_t index, float sc);

  void SetInstanceScale(float x, float y, float z) { SetInstanceScale(vec3(x, y, z)); }

  void SetInstanceScale(const vec3 &scale);

  void SetInstanceAngleSingle(size_t index, float ang);

  void SetInstanceAngle(float x, float y, float z) { SetInstanceAngle(vec3(x, y, z)); }

  void SetInstanceAngle(const vec3 &angle) {
    SetInstanceAngleSingle(0, angle.x);
    SetInstanceAngleSingle(1, angle.y);
    SetInstanceAngleSingle(2, angle.z);
  }

  void SetInstanceUserData(const vec3 &data) { instUserData_ = data; }
};

//****************************************************************************
// ParticleRenderer2D
//	2D render object utilizing hardware instancing
//****************************************************************************
class ParticleRenderer2D : public ParticleRendererBase, public Sprite2D {
public:
  ParticleRenderer2D();

  virtual void Render();

  virtual void Copy(RenderObject *src);
};

//****************************************************************************
// ParticleRenderer3D
//	3D render object utilizing hardware instancing
//****************************************************************************
class ParticleRenderer3D : public ParticleRendererBase, public Sprite3D {
public:
  ParticleRenderer3D();

  virtual void Render();

  virtual void Copy(RenderObject *src);
};

class MeshManager;

class DxMeshData {
public:
  friend MeshManager;

protected:
  String name_;
  MeshManager *manager_;
  std::atomic<bool> bLoad_;

public:
  DxMeshData();
  virtual ~DxMeshData();

  void SetName(const String &name) { name_ = name; }

  String &GetName() { return name_; }

  virtual bool CreateFromFileReader(Rc<gstd::FileReader> reader) = 0;
};

class DxMesh : public RenderObject {
public:
  friend MeshManager;

  enum {
    MESH_METASEQUOIA,
  };

protected:
  Rc<DxMeshData> data_;
  u8color4 color_;

  Rc<DxMeshData> _GetFromManager(const String &name);
  void _AddManager(const String &name, Rc<DxMeshData> data);

public:
  DxMesh();
  virtual ~DxMesh();

  virtual void Copy(RenderObject *src);

  virtual void Release();
  bool CreateFromFile(const String &path);
  virtual bool CreateFromFileReader(Rc<gstd::FileReader> reader) = 0;
  virtual bool CreateFromFileInLoadThread(const String &path, int type);
  virtual bool CreateFromFileInLoadThread(const String &path) = 0;
  virtual String GetPath() = 0;

  virtual void Render() = 0;
  virtual void Render(const vec2 &angX, const vec2 &angY, const vec2 &angZ) = 0;

  virtual void Render(const String &nameAnime, int time) { Render(); }

  virtual void Render(const String &nameAnime, int time, const vec2 &angX, const vec2 &angY,
                             const vec2 &angZ) {
    Render(angX, angY, angZ);
  }

  void SetColor(u8color4 color) { color_ = color; }

  void SetColorRGB(u8color4 color) { color_ = (color_ & 0xff000000) | (color & 0x00ffffff); }

  void SetAlpha(int alpha) { color_ = (color_ & 0x00ffffff) | ((byte)alpha << 24); }

  // std::Rc<RenderBlocks> CreateRenderBlocks() { return nullptr; }
  virtual mat4 GetAnimationMatrix(const String &nameAnime, double time) {
    mat4 mat;
    D3DXMatrixIdentity(&mat);
    return mat;
  }
};

class DxMeshInfoPanel;

//****************************************************************************
// MeshManager
//	Manager class for all mesh resources
//****************************************************************************
class MeshManager : public AssetManager<DxMesh>, public Singleton<MeshManager> {
  friend class Singleton;
  friend DxMeshData;
  friend DxMesh;
  friend DxMeshInfoPanel;

protected:
  gstd::CriticalSection lock_;

  BTreeMap<String, Rc<DxMesh>> mapMesh_;
  BTreeMap<String, Rc<DxMeshData>> mapMeshData_;

  Rc<DxMeshInfoPanel> panelInfo_;

  void _AddMeshData(const String &name, Rc<DxMeshData> data);
  Rc<DxMeshData> _GetMeshData(const String &name);
  void _ReleaseMeshData(const String &name);

public:
  MeshManager();
  virtual ~MeshManager();

  static MeshManager *GetBase() { return thisBase_; }

  bool Initialize();

  gstd::CriticalSection &GetLock() { return lock_; }

  virtual void Clear();
  virtual void Add(const String &name, Rc<DxMesh> mesh);
  virtual void Release(const String &name);
  virtual bool IsDataExists(const String &name);

  Rc<DxMesh> CreateFromFileInLoadThread(const String &path, int type);

  void SetInfoPanel(Rc<DxMeshInfoPanel> panel) { panelInfo_ = panel; }
};

class DxMeshInfoPanel : public gstd::ILoggerPanel {
public:
  struct MeshDisplay {
    enum Column {
      Address,
      Name,
      FullPath,
      Uses,
      _NoSort,
    };

    uintptr_t address;
    String strAddress;
    String fileName;
    String fullPath;
    int usageCount;

    static const ImGuiTableSortSpecs *imguiSortSpecs;
    static bool IMGUI_CDECL Compare(const MeshDisplay &a, const MeshDisplay &b);
  };

protected:
  Vec<MeshDisplay> listDisplay_;

public:
  DxMeshInfoPanel();

  virtual void Initialize(const String &name);

  virtual void Update();
  virtual void ProcessGui();
};
} // namespace danmakufu