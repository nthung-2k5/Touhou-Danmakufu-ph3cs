#pragma once

#include "danmakufu/core/Macros.hpp"
#include <concepts>
#include <numeric>

#include "danmakufu/core/Memory.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/Pipeline.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/UBO.hpp"
#include "danmakufu/graphics/Vertex.hpp"
#include "danmakufu/graphics/VertexBuffer.hpp"

namespace danmakufu {
namespace script {
class DrawableObject;
}

//****************************************************************************
// Transform
//****************************************************************************
struct Transform {
  vec3 position{0.f};
  vec3 angle{0.f}; // radians, applied Z (roll), then X (pitch), then Y (yaw) - the instancing shaders do the same
  vec3 scale{1.f};
  Rc<mat4> relativeMatrix; // parent transform, e.g. ObjRender_SetRelativeObject
  bool disableMatrixTransform{false};

  mat4 toMatrix() const;
};

//****************************************************************************
// Material
//****************************************************************************
struct Material {
  Rc<Texture> texture;
  Weak<Texture> renderTarget;
  Rc<Program> shader; // null = use the object's built-in default (see RenderObject::defaultShader)
};

//****************************************************************************
// RenderContext
//	Per-layer draw state supplied by FrameRenderer. Camera/fog/light are
//	pushed fresh by every RenderObject::record() call rather than once per
//	layer: 2D and 3D built-in shaders disagree about what fragment uniform
//	slot 0 means (see Graphics/shaders/*.glsl), so if 2D and 3D objects are
//	interleaved within a sub-layer's draw order, "push once per layer" would
//	get silently clobbered by whichever family drew last.
//
//	Two cameras are carried because the World layer mixes both coordinate
//	systems - 3D primitives use the perspective world camera, 2D primitives
//	drawn into the same layer (the STG playfield's 2D elements) use the
//	orthographic screen camera. Each RenderObject::record() picks whichever
//	one matches its own vertex format.
//****************************************************************************
struct RenderContext {
  const CameraData &camera2D; // orthographic screen camera - Vertex2D objects
  const CameraData &camera3D; // perspective world camera - Vertex3D objects
  const FogData &fog;
  const LightData &light;
  bool hasDepthTarget;
  float time;

  // Set by FrameRenderer from SubLayer::shaderOverride; when non-null it takes priority over
  // both the object's material.shader and its built-in default.
  Rc<Program> shaderOverride;

  // The size of the framebuffer drawn into, in pixels (for SCREEN_UV)
  vec2 targetSize{0.f};
};

//****************************************************************************
// RenderObject
//	Base class for every ObjRender-family script object.
//****************************************************************************
class RenderObject {
protected:
  script::DrawableObject *mParent{nullptr};

public:
  Transform transform;
  Material material;
  u8color4 color{255, 255, 255, 255}; // multiplies the object's vertex colors (SetColor/SetAlpha)

  BlendMode blendMode{BlendMode::ALPHA};
  CullMode cullMode{CullMode::NONE};
  bool depthTest{false};
  bool depthWrite{false};
  bool useScreenCamera{false}; // a 3D mesh drawn with the flat screen camera (ObjMesh_SetCoordinate2D): y runs down, units are pixels
  bool invertRGB{false}; // BlendMode::ALPHA_INV's RGB inversion, applied in the pixel shader

  TextureFilter minFilter{TextureFilter::Linear};
  TextureFilter magFilter{TextureFilter::Linear};
  TextureFilter mipFilter{TextureFilter::Linear};
  bool textureWrap{false}; // sample outside 0..1 by repeating (user-built meshes, like the old D3D9 default)

  RenderLayer layer{RenderLayer::World};
  u16 subLayer{0};
  DrawKey drawKey; // its place among the objects of its sub-layer
  bool visible{true};

  RenderObject() = default;
  virtual ~RenderObject() = default;

  // Issues this object's draw calls into the framebuffer FrameRenderer::drawLayer() bound for its
  // layer. All GL state (program, VAO, blend/cull/depth, uniforms) is set here per draw.
  virtual void record(const RenderContext &ctx) = 0;

  virtual void copy(const RenderObject *src) {
    if (!src) return;
    transform = src->transform;
    material = src->material;
    color = src->color;
    blendMode = src->blendMode;
    cullMode = src->cullMode;
    depthTest = src->depthTest;
    depthWrite = src->depthWrite;
    invertRGB = src->invertRGB;
    useScreenCamera = src->useScreenCamera;
    minFilter = src->minFilter;
    magFilter = src->magFilter;
    mipFilter = src->mipFilter;
    textureWrap = src->textureWrap;
    layer = src->layer;
    subLayer = src->subLayer;
    drawKey = src->drawKey;
    visible = src->visible;
    mParent = src->mParent;
  }

  virtual void calculateWeightCenter() {}

  // The matrix the object is drawn with (Sprite3D billboards bake the rest into their vertices)
  virtual mat4 modelMatrix() const { return transform.toMatrix(); }

  void setParentReference(script::DrawableObject *obj) { mParent = obj; }

protected:
  // The built-in shader to fall back to when material.shader is unset.
  virtual const Rc<Program> &defaultShader() const = 0;

  // Shared draw-call plumbing used by every subclass: applies this object's blend/cull/depth
  // state, binds program/VAO/buffers/sampler/texture, writes CameraData+ObjectData (and
  // Fog/Light for 3D-family vertex formats) into the uniform ring, and issues the indexed draw.
  // `vertexFormat` determines the VAO's vertex layout (see Graphics/shaders/sprite2d.glsl's
  // binding contract).
  // `instanceBuffer`/`instanceCount` are only used for the Vertex{2D,3D}Instanced formats -
  // when set, instanceBuffer is bound at vertex buffer slot 1 and the draw call issues
  // `instanceCount` instances instead of 1.
  void recordIndexed(
    VertexFormat vertexFormat, PrimitiveType primitive, GraphicsBuffer &vertexBuffer, GraphicsBuffer &indexBuffer,
    u32 indexCount, const RenderContext &ctx, GraphicsBuffer *instanceBuffer = nullptr, u32 instanceCount = 1
  );
};

//****************************************************************************
// RenderMesh<TVertex>
//	Generic primitive object with directly-editable vertex/index data
//	(ObjPrim2D / ObjPrim3D). TVertex is Vertex2D or Vertex3D.
//****************************************************************************
template <IsVertexType TVertex> class RenderMesh : public RenderObject {
  static constexpr bool is3D = std::same_as<TVertex, Vertex3D>;

public:
  RenderMesh() { textureWrap = true; }

protected:
  Vec<TVertex> mVertices;
  Vec<u16> mIndices;
  PrimitiveType mPrimitiveType{PrimitiveType::TriangleList};
  bool mSequentialIndices{true};

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  bool mDirty{true};

  void uploadIfDirty() {
    if (!mDirty) return;

    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "RenderMesh.vbo", BufferType::Vertex, BufferUsage::Dynamic, std::max<size_t>(vertexBytes.size(), 1)
      );
    }
    mVertexBuffer->update(vertexBytes);

    const auto indexBytes = memory::asBytes(mIndices);
    if (!mIndexBuffer) {
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "RenderMesh.ibo", BufferType::Index, BufferUsage::Dynamic, std::max<size_t>(indexBytes.size(), 1)
      );
    }
    mIndexBuffer->update(indexBytes);

    mDirty = false;
  }

  u32 cachedIndexCount() const { return static_cast<u32>(mIndices.size()); }

public:
  void copy(const RenderObject *src) override {
    RenderObject::copy(src);
    if (const auto *meshSrc = dynamic_cast<const RenderMesh *>(src)) {
      mPrimitiveType = meshSrc->mPrimitiveType;
      mVertices = meshSrc->mVertices;
      mIndices = meshSrc->mIndices;
      mSequentialIndices = meshSrc->mSequentialIndices;
      mDirty = true;
    }
  }

  void record(const RenderContext &ctx) override {
    if (!visible || mVertices.empty() || mIndices.size() < 2) return;

    uploadIfDirty();

    const VertexFormat format = is3D ? VertexFormat::Vertex3D : VertexFormat::Vertex2D;
    recordIndexed(format, mPrimitiveType, *mVertexBuffer, *mIndexBuffer, cachedIndexCount(), ctx);
  }

  PROPERTY(primitiveType, mPrimitiveType)

  void vertexCount(const size_t count) {
    mVertices.resize(std::min<size_t>(count, 65536));

    // An index list of the script's own that points past the new end would draw vertices that are not there: drop it.
    if (!mSequentialIndices &&
        std::ranges::any_of(mIndices, [this](const u16 index) { return index >= mVertices.size(); })) {
      mSequentialIndices = true;
    }

    // The old ObjPrim API drew its vertex list in order (no index buffer): keep 0..n-1 indices unless the
    // script supplied its own.
    if (mSequentialIndices) {
      mIndices.resize(mVertices.size());
      std::iota(mIndices.begin(), mIndices.end(), static_cast<u16>(0));
    }
    mDirty = true;
  }

  size_t vertexCount() const { return mVertices.size(); }

  TVertex *vertex(const size_t index) { return index < mVertices.size() ? &mVertices[index] : nullptr; }

  void markDirty() { mDirty = true; }

  void indices(const Vec<u16> &newIndices) {
    mSequentialIndices = false;
    mIndices = newIndices;
    mDirty = true;
  }

  const Vec<u16> &indices() const { return mIndices; }

  // Back to drawing the vertices in order (0..n-1), as before any index list was set.
  void sequentialIndices() {
    mSequentialIndices = true;
    mIndices.resize(mVertices.size());
    std::iota(mIndices.begin(), mIndices.end(), static_cast<u16>(0));
    mDirty = true;
  }

protected:
  const Rc<Program> &defaultShader() const override {
    const ShaderManager &shaders = ShaderManager::instance();
    return is3D ? shaders.sprite3d() : shaders.sprite2d();
  }
};

using MeshPrimitive2D = RenderMesh<Vertex2D>;
using MeshPrimitive3D = RenderMesh<Vertex3D>;

//****************************************************************************
// SpriteRects
//	The part of the texture a sprite shows and the quad it is shown on. Either may be unset. With `fitTexture` (the sprites scripts
//	make) an unset source is the whole texture, and an unset destination as large as the source, from the object's position to the
//	right and down; the texture's size is asked for when it is needed, so the order things are set in does not matter. Without a
//	texture, or without `fitTexture`, unset means nothing of the texture on a quad of 1 x 1.
//****************************************************************************
struct SpriteRects {
  Option<rect> source; // texture pixels; fractions are kept (a background scrolled by half a pixel a frame moves smoothly)
  Option<rect> destination;
  bool centered{false}; // the unset destination is centred on the position instead
  bool fitTexture{false};

  [[nodiscard]] rect sourceOn(const Texture *texture) const;
  [[nodiscard]] rect destinationOn(const Texture *texture) const;

  void setDestination(const rect r) {
    destination = r;
    centered = false;
  }

  // Centred, at the size of the source: as it is now, or with no source set yet, whatever it turns out to be
  void center();
};

//****************************************************************************
// Sprite2D
//	4-vertex quad (ObjSprite2D). Top-left, top-right, bottom-left, bottom-right.
//****************************************************************************
class Sprite2D final : public RenderObject {
  Array<Vertex2D, 4> mVertices{};
  Array<u16, 6> mIndices{0, 1, 2, 2, 1, 3};

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  bool mDirty{true};

  SpriteRects mRects;
  uvec2 mTextureSize{0}; // the texture the vertices were made for

  void rebuildVertices();

public:
  void record(const RenderContext &ctx) override;
  void copy(const RenderObject *src) override;

  void sourceRect(rect rect);
  void destinationRect(rect rect);
  void destinationCenter();
  void fitTexture(bool fit);
  [[nodiscard]] const SpriteRects &rects() const { return mRects; }

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().sprite2d(); }
};

//****************************************************************************
// Sprite3D
//	4-vertex quad in 3D space (ObjSprite3D), optional billboard mode.
//****************************************************************************
class Sprite3D final : public RenderObject {
  Array<Vertex3D, 4> mVertices{};
  Array<u16, 6> mIndices{0, 1, 2, 2, 1, 3};

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  bool mDirty{true};

  bool mBillboard{false};
  SpriteRects mRects;
  uvec2 mTextureSize{0}; // the texture the vertices were made for

  void rebuildVertices();

public:
  mat4 modelMatrix() const override;

  void record(const RenderContext &ctx) override;
  void copy(const RenderObject *src) override;

  void sourceRect(rect rect);
  void destinationRect(rect rect);
  void sourceDestRect(rect rect);
  void fitTexture(bool fit);
  [[nodiscard]] const SpriteRects &rects() const { return mRects; }

  PROPERTY(billboardMode, mBillboard)

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().sprite3d(); }
};

//****************************************************************************
// QuadBatch2D
//	Many placed quads drawn with one draw call, filled by the engine rather than
//	by a script (stage::ShotManager: one quad per bullet). Each quad is a Sprite2D
//	with its transform and colour already applied to the vertices, so the
//	batch's own transform stays the identity and its colour white. Indices are
//	16-bit, so a batch holds at most MAX_QUADS quads.
//****************************************************************************
class QuadBatch2D final : public RenderObject {
  Vec<Vertex2D> mVertices;

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  size_t mIndexedQuads{0}; // how many quads the index buffer covers
  bool mDirty{false};

public:
  static constexpr size_t MAX_QUADS = 65536 / 4;

  // The four corners of what a Sprite2D with this source and destination rectangle, model matrix and colour draws, in the order
  // Sprite2D uses (top-left, top-right, bottom-left, bottom-right). `textureWrap` is what Sprite2D would set: whether the source
  // rectangle reaches past the texture.
  static Array<Vertex2D, 4> placeQuad(
    const Texture *texture, irect sourceRect, rect destinationRect, const mat4 &model, u8color4 color, bool &textureWrap
  );

  void clear() {
    mVertices.clear();
    mDirty = true;
  }

  size_t quadCount() const { return mVertices.size() / 4; }

  bool full() const { return quadCount() >= MAX_QUADS; }

  void addQuad(const Array<Vertex2D, 4> &corners) {
    mVertices.insert(mVertices.end(), corners.begin(), corners.end());
    mDirty = true;
  }

  void record(const RenderContext &ctx) override;

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().sprite2d(); }
};

//****************************************************************************
// QuadBatchPool
//	Draws what would each be a Sprite2D of its own (a bullet, an item) through
//	QuadBatch2Ds it reuses from frame to frame. A sprite joins the batch queued
//	last in its sub-layer when nothing else was queued there since and the batch
//	draws with the same texture, shader, blend mode and sampling; otherwise it
//	starts a new batch. So the picture is the one the sprites would draw, in the
//	same order, with far fewer draws.
//****************************************************************************
class QuadBatchPool {
  Vec<Box<QuadBatch2D>> mBatches;
  size_t mUsed{0}; // the first mUsed batches hold this frame's sprites

public:
  struct Sprite {
    const Rc<Texture> &texture;
    const Rc<Program> &shader; // null: the built-in one
    BlendMode blend;
    TextureFilter minFilter;
    TextureFilter magFilter;
    RenderLayer layer;
    u16 subLayer;
    irect sourceRect;
    rect destinationRect;
    mat4 model; // Transform::toMatrix() of the sprite
    u8color4 color;
  };

  // Once a frame, before the first draw: the frame renderer let go of the last frame's batches when it drew them
  void reset() { mUsed = 0; }

  void draw(RenderLayerStack &layers, const Sprite &sprite);
};

//****************************************************************************
// StripBatch2D
//	Many 2D triangle strips (a curve laser's body each) in one draw call: each strip's vertices in
//	order, and a restart index between strips, so the triangles are the ones each strip would draw
//	on its own, in the same order. The engine fills it, not a script; like a primitive object it
//	repeats the texture past its edges.
//****************************************************************************
class StripBatch2D final : public RenderObject {
  Vec<Vertex2D> mVertices;
  Vec<u16> mIndices;

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  bool mDirty{false};

public:
  // GL_PRIMITIVE_RESTART_FIXED_INDEX's index for 16-bit indices: a batch holds the vertices below it
  static constexpr u16 RESTART = 0xFFFF;
  static constexpr size_t MAX_VERTICES = RESTART;

  StripBatch2D() { textureWrap = true; }

  void clear() {
    mVertices.clear();
    mIndices.clear();
    mDirty = true;
  }

  bool fits(const size_t vertexCount) const { return mVertices.size() + vertexCount <= MAX_VERTICES; }

  // Room for a strip of `vertexCount` vertices, for the caller to fill
  Span<Vertex2D> addStrip(size_t vertexCount);

  void record(const RenderContext &ctx) override;

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().sprite2d(); }
};

//****************************************************************************
// StripBatchPool
//	Draws what would each be a triangle-strip MeshPrimitive2D of its own (a curve laser's body)
//	through StripBatch2Ds it reuses from frame to frame, by QuadBatchPool's rule: a strip joins the
//	batch queued last in its sub-layer when nothing else was queued there since and the batch draws
//	with the same texture, shader, blend mode, sampling and colour; otherwise it starts a new batch.
//****************************************************************************
class StripBatchPool {
  Vec<Box<StripBatch2D>> mBatches;
  size_t mUsed{0}; // the first mUsed batches hold this frame's strips

public:
  struct Strip {
    const Rc<Texture> &texture;
    const Rc<Program> &shader; // null: the built-in one
    BlendMode blend;
    TextureFilter minFilter;
    TextureFilter magFilter;
    u8color4 color; // the shader's object colour (g_Color), the vertices' colours multiplied by it
    RenderLayer layer;
    u16 subLayer;
  };

  // Once a frame, before the first draw: the frame renderer let go of the last frame's batches when it drew them
  void reset() { mUsed = 0; }

  // Room for the strip's `vertexCount` vertices (in world space, as the strip would hold them), for the caller to fill;
  // empty if a strip that long cannot be drawn (more than StripBatch2D::MAX_VERTICES vertices).
  Span<Vertex2D> draw(RenderLayerStack &layers, const Strip &strip, size_t vertexCount);
};

//****************************************************************************
// SpriteList2D
//	Batch of 2D sprites sharing one draw call (ObjSpriteList2D). Pre-allocates
//	GPU storage for `maxSprites` quads to avoid resizing VRAM mid-game.
//****************************************************************************
class SpriteList2D final : public RenderObject {
  Vec<Vertex2D> mVertices;
  Vec<u16> mIndices;

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  bool mDirty{false};

  size_t mMaxSprites;
  size_t mCurrentSpriteCount{0};

  SpriteRects mRects;
  u8color4 mVertexColor{255, 255, 255, 255};

  bool mClosed{false};
  bool mAutoClear{false};

  void appendQuad(const Array<Vertex2D, 4> &verts);

public:
  explicit SpriteList2D(size_t maxSprites = 10000);

  void record(const RenderContext &ctx) override;
  void copy(const RenderObject *src) override;

  void clear();
  void addSprite(vec3 localPosition, float localAngleZ = 0.0f, vec3 localScale = vec3{1.f});

  void sourceRect(const rect rect) { mRects.source = rect; }

  void destinationRect(const rect rect) { mRects.setDestination(rect); }

  void fitTexture(const bool fit) { mRects.fitTexture = fit; }

  [[nodiscard]] const SpriteRects &rects() const { return mRects; }

  void destinationCenter();

  void spriteColor(const u8color4 c) { mVertexColor = c; }

  size_t renderedVertexCount() const { return mCurrentSpriteCount * 4; }

  void closeVertex() { mClosed = true; }

  void autoClearVertex(const bool clear) { mAutoClear = clear; }

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().sprite2d(); }
};

//****************************************************************************
// ParticleList2D / ParticleList3D
//	Hardware-instanced particle lists (ObjParticleList). A single quad
//	(Vertex2D or Vertex3D) drawn `instanceCount()` times with per-instance
//	color/position/scale/angle/user-data from InstanceData.
//****************************************************************************
class ParticleList2D final : public RenderObject {
  Array<Vertex2D, 4> mVertices{};
  Array<u16, 6> mIndices{0, 1, 2, 2, 1, 3};
  Vec<InstanceData> mInstances;

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  Box<GraphicsBuffer> mInstanceBuffer;
  bool mVertexDirty{true};
  bool mInstanceDirty{true};

  rect mSourceRect;
  rect mDestinationRect;

  void rebuildVertices();
  void uploadIfDirty();

public:
  void copy(const RenderObject *src) override;
  void record(const RenderContext &ctx) override;

  void sourceRect(rect rect);
  void destinationRect(rect rect);

  void clearInstances();
  void addInstance(const InstanceData &instance);

  size_t instanceCount() const { return mInstances.size(); }

  const InstanceData *instance(const size_t index) const {
    return index < mInstances.size() ? &mInstances[index] : nullptr;
  }

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().instanced2d(); }
};

class ParticleList3D final : public RenderObject {
  Array<Vertex3D, 4> mVertices{};
  Array<u16, 6> mIndices{0, 1, 2, 2, 1, 3};
  Vec<InstanceData> mInstances;

  Box<GraphicsBuffer> mVertexBuffer;
  Box<GraphicsBuffer> mIndexBuffer;
  Box<GraphicsBuffer> mInstanceBuffer;
  bool mVertexDirty{true};
  bool mInstanceDirty{true};

  bool mBillboard{false};
  rect mSourceRect;
  rect mDestinationRect;

  void rebuildVertices();
  void uploadIfDirty();

public:
  void copy(const RenderObject *src) override;
  void record(const RenderContext &ctx) override;

  void sourceRect(rect rect);
  void destinationRect(rect rect);

  PROPERTY(billboardMode, mBillboard)

  void clearInstances();
  void addInstance(const InstanceData &instance);

  size_t instanceCount() const { return mInstances.size(); }

  InstanceData *instance(const size_t index) { return index < mInstances.size() ? &mInstances[index] : nullptr; }

protected:
  const Rc<Program> &defaultShader() const override { return ShaderManager::instance().instanced3d(); }
};
} // namespace danmakufu
