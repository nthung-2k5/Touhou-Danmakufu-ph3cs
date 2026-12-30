#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"

#include "danmakufu/graphics/GLState.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/Camera.hpp"

#include <glm/ext/matrix_transform.hpp>

#include <cmath>
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

//*******************************************************************
// Transform
//*******************************************************************
mat4 Transform::toMatrix() const {
  mat4 mat = glm::translate(mat4{1.f}, position);
  // Roll (Z) first, then pitch (X), then yaw (Y): D3DXMatrixRotationYawPitchRoll, the order of the original engine. So a flat
  // floor made with angleX = -90 turns in place with angleZ.
  // (each turn is only worked out when there is one: most objects, every shot among them, turn about z at most)
  if (angle.y != 0.f) mat = glm::rotate(mat, angle.y, vec3{0, 1, 0});
  if (angle.x != 0.f) mat = glm::rotate(mat, angle.x, vec3{1, 0, 0});
  if (angle.z != 0.f) mat = glm::rotate(mat, angle.z, vec3{0, 0, 1});
  mat = glm::scale(mat, scale);

  if (relativeMatrix && !disableMatrixTransform) {
    mat = *relativeMatrix * mat;
  }

  return mat;
}

//*******************************************************************
// RenderObject
//*******************************************************************
void RenderObject::recordIndexed(
  const VertexFormat vertexFormat, const PrimitiveType primitive, GraphicsBuffer &vertexBuffer,
  GraphicsBuffer &indexBuffer, const u32 indexCount, const RenderContext &ctx, GraphicsBuffer *instanceBuffer,
  const u32 instanceCount
) {
  if (indexCount == 0 || instanceCount == 0) return;

  // (a reference: this runs for every draw call, and copying the pointer costs atomic reference counting)
  const Rc<Program> &shader = ctx.shaderOverride ? ctx.shaderOverride
                                                 : (material.shader ? material.shader : defaultShader());
  if (!shader || shader->state() != AssetState::Ready) return;

  GLState &state = engine().graphics().glState();
  PipelineCache &cache = engine().graphics().pipelines();

  state.useProgram(shader->handle());
  // A shader that reads the screen (hint_screen_texture) gets a copy of what is drawn so far, made by the frame renderer
  shader->applyUniforms(shader->readsScreen() ? engine().frameRenderer().screenTexture() : nullptr);
  const ShaderRenderOverrides &overrides = shader->renderOverrides(); // a shader's render_mode wins over the object's own state
  state.apply(
    overrides.blend.value_or(blendMode), overrides.cull.value_or(cullMode), overrides.depthTest.value_or(depthTest),
    overrides.depthWrite.value_or(depthWrite), ctx.hasDepthTarget
  );

  const GLuint vao = cache.vertexArray(vertexFormat);
  state.bindVertexArray(vao);
  vertexBuffer.bindAsVertexBuffer(vao, 0, cache.stride(vertexFormat, 0));
  if (instanceBuffer) {
    instanceBuffer->bindAsVertexBuffer(vao, 1, cache.stride(vertexFormat, 1));
  }
  indexBuffer.bindAsIndexBuffer(vao);

  const bool hasTexture = material.texture && material.texture->state() == AssetState::Ready;
  if (hasTexture) {
    const SamplerKey samplerKey{minFilter, magFilter, mipFilter, textureWrap};
    glBindTextureUnit(0, material.texture->handle());
    glBindSampler(0, cache.sampler(samplerKey));
  }

  const vec4 colorVec = static_cast<vec4>(color4{color});

  const ObjectData objectData{
    .modelMatrix = modelMatrix(),
    .color = colorVec,
    .time = ctx.time,
    .flags = (hasTexture ? OBJECT_FLAG_HAS_TEXTURE : 0u) | (invertRGB ? OBJECT_FLAG_INVERT_RGB : 0u),
    .targetSize = ctx.targetSize,
  };

  const bool is3DFamily = vertexFormat == VertexFormat::Vertex3D || vertexFormat == VertexFormat::Vertex3DInstanced;
  const CameraData &camera = is3DFamily && !useScreenCamera ? ctx.camera3D : ctx.camera2D;

  UniformStream &uniforms = engine().graphics().uniforms();
  uniforms.push(UniformStream::CAMERA, camera);
  uniforms.push(UniformStream::OBJECT, objectData);

  if (is3DFamily) {
    uniforms.push(UniformStream::FOG, ctx.fog);
    uniforms.push(UniformStream::LIGHT, ctx.light);
  }

  glDrawElementsInstanced(
    primitiveMode(primitive), static_cast<GLsizei>(indexCount), GL_UNSIGNED_SHORT, nullptr,
    static_cast<GLsizei>(instanceCount)
  );
}

//*******************************************************************
// SpriteRects
//*******************************************************************
namespace {
uvec2 sizeOf(const Texture *texture) { return texture ? uvec2{texture->width(), texture->height()} : uvec2{0}; }

bool hasSize(const Texture *texture) { return texture && texture->width() > 0 && texture->height() > 0; }
} // namespace

rect SpriteRects::sourceOn(const Texture *texture) const {
  if (source || !fitTexture || !hasSize(texture)) return source.value_or(rect{});
  return rect{0.f, 0.f, static_cast<float>(texture->width()), static_cast<float>(texture->height())};
}

rect SpriteRects::destinationOn(const Texture *texture) const {
  if (destination) return *destination;

  const rect shown = sourceOn(texture);
  const vec2 size{std::abs(shown.width()), std::abs(shown.height())}; // (a mirrored source has a negative one)
  if (centered) return rect{-size / 2.f, size};
  if (fitTexture && hasSize(texture)) return rect{vec2{0.f}, size};
  return rect{0.f, 0.f, 1.f, 1.f};
}

void SpriteRects::center() {
  if (source || !fitTexture) {
    const rect shown = source.value_or(rect{});
    const vec2 size{shown.width(), shown.height()};
    setDestination(rect{-size / 2.f, size});
  } else {
    destination.reset();
    centered = true;
  }
}

//*******************************************************************
// Sprite2D
//*******************************************************************
void Sprite2D::rebuildVertices() {
  const vec2 texSize = material.texture ? vec2{material.texture->width(), material.texture->height()} : vec2{1.f, 1.f};
  mTextureSize = sizeOf(material.texture.get());
  const rect source = mRects.sourceOn(material.texture.get());
  const rect destination = mRects.destinationOn(material.texture.get());

  const vec2 uvMin = vec2{source.x(), source.y()} / texSize;
  const vec2 uvMax = vec2{source.x() + source.width(), source.y() + source.height()} / texSize;

  const vec2 posMin = destination.top_left();
  const vec2 posMax = destination.bottom_right();

  // A source rectangle that reaches past the texture (a scrolling background) wants it repeated, like D3D's default
  textureWrap = uvMin.x < -0.0001f || uvMin.y < -0.0001f || uvMax.x > 1.0001f || uvMax.y > 1.0001f;

  // Vertices stay white: the object colour is applied once, via ObjectData.color in the shader.
  mVertices[0] = {.position = {posMin.x, posMin.y, 0.f}, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMin.x, uvMin.y}};
  mVertices[1] = {.position = {posMax.x, posMin.y, 0.f}, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMax.x, uvMin.y}};
  mVertices[2] = {.position = {posMin.x, posMax.y, 0.f}, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMin.x, uvMax.y}};
  mVertices[3] = {.position = {posMax.x, posMax.y, 0.f}, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMax.x, uvMax.y}};
}

void Sprite2D::record(const RenderContext &ctx) {
  if (!visible) return;

  if (mDirty || mTextureSize != sizeOf(material.texture.get())) {
    rebuildVertices();

    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "Sprite2D.vbo", BufferType::Vertex, BufferUsage::Dynamic, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);

    if (!mIndexBuffer) {
      const auto indexBytes = memory::asBytes(mIndices);
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "Sprite2D.ibo", BufferType::Index, BufferUsage::Static, indexBytes.size()
      );
      mIndexBuffer->update(indexBytes);
    }

    mDirty = false;
  }

  recordIndexed(VertexFormat::Vertex2D, PrimitiveType::TriangleList, *mVertexBuffer, *mIndexBuffer, 6, ctx);
}

void Sprite2D::copy(const RenderObject *src) {
  RenderObject::copy(src);
  if (const auto *spriteSrc = dynamic_cast<const Sprite2D *>(src)) {
    mRects = spriteSrc->mRects;
    mDirty = true;
  }
}

void Sprite2D::sourceRect(const rect rect) {
  mRects.source = rect;
  mDirty = true;
}

void Sprite2D::destinationRect(const rect rect) {
  mRects.setDestination(rect);
  mDirty = true;
}

void Sprite2D::destinationCenter() {
  mRects.center();
  mDirty = true;
}

void Sprite2D::fitTexture(const bool fit) {
  mRects.fitTexture = fit;
  mDirty = true;
}

//*******************************************************************
// Sprite3D
//*******************************************************************
void Sprite3D::rebuildVertices() {
  const vec2 texSize = material.texture ? vec2{material.texture->width(), material.texture->height()} : vec2{1.f, 1.f};
  mTextureSize = sizeOf(material.texture.get());
  const rect source = mRects.sourceOn(material.texture.get());
  const rect destination = mRects.destinationOn(material.texture.get());

  const vec2 uvMin = vec2{source.x(), source.y()} / texSize;
  const vec2 uvMax = vec2{source.x() + source.width(), source.y() + source.height()} / texSize;

  // A source rectangle that reaches past the texture (a scrolling plane of water) wants it repeated, like D3D's default
  textureWrap = uvMin.x < -0.0001f || uvMin.y < -0.0001f || uvMax.x > 1.0001f || uvMax.y > 1.0001f;

  // Non-billboard: a flat quad on the local XY plane, facing +Z, transformed by the object's
  // model matrix like any other 3D primitive.
  vec3 right{1, 0, 0};
  vec3 up{0, 1, 0};
  vec3 normal{0, 0, 1};

  // Billboard, as in Danmakufu ph3 (Sprite3D::_CreateWorldTransformMaxtrix: scale, then the object's angles, then the camera's own
  // rotation, then the position): the quad is scaled and turned by its angles in its own plane first, and only then laid to face the
  // camera. So an angle of 180 about Y mirrors the picture and one about Z spins it on the screen, but neither turns it away.
  // All of that is baked into the vertices here; modelMatrix() leaves only the position for billboards.
  mat3 turn{1.f};
  vec3 scaleV{1.f};
  if (mBillboard) {
    const mat4 &viewT = engine().graphics().camera()->viewTransposedMatrix();
    right = vec3{viewT[0]};
    up = vec3{viewT[1]};
    normal = vec3{viewT[2]};
    mat4 r{1.f};
    r = glm::rotate(r, transform.angle.y, vec3{0, 1, 0});
    r = glm::rotate(r, transform.angle.x, vec3{1, 0, 0});
    r = glm::rotate(r, transform.angle.z, vec3{0, 0, 1});
    turn = mat3{r};
    scaleV = transform.scale;
  }
  const auto place = [&](const vec3 &local) {
    if (!mBillboard) return right * local.x + up * local.y;
    const vec3 t = turn * (local * scaleV);
    return right * t.x + up * t.y + normal * t.z;
  };
  if (mBillboard) normal = place(vec3{0, 0, 1}) - place(vec3{0, 0, 0});

  // As in Danmakufu ph3 (Sprite3D::SetDestinationRect): the destination rectangle's coordinates are the quad's own, so its `top`
  // is the y of the corner that shows the picture's top row. With y pointing up in the world a centred rectangle ({-h/2, ..})
  // therefore lays the picture upside down, and scripts (stage 1's tilted planes, for one) are drawn for that.
  const vec2 halfSize = vec2{destination.width(), destination.height()} / 2.f;
  const vec2 center = destination.center();

  const vec3 tl = place(vec3{center.x - halfSize.x, center.y - halfSize.y, 0});
  const vec3 tr = place(vec3{center.x + halfSize.x, center.y - halfSize.y, 0});
  const vec3 bl = place(vec3{center.x - halfSize.x, center.y + halfSize.y, 0});
  const vec3 br = place(vec3{center.x + halfSize.x, center.y + halfSize.y, 0});

  mVertices[0] = {.position = tl, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMin.x, uvMin.y}, .normal = normal};
  mVertices[1] = {.position = tr, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMax.x, uvMin.y}, .normal = normal};
  mVertices[2] = {.position = bl, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMin.x, uvMax.y}, .normal = normal};
  mVertices[3] = {.position = br, .color = u8color4{255, 255, 255, 255}, .texCoord = {uvMax.x, uvMax.y}, .normal = normal};
}

mat4 Sprite3D::modelMatrix() const {
  if (!mBillboard) return transform.toMatrix();
  // (the angles and the scale are already in the vertices; a parent object only moves the position, as in the original)
  vec3 position = transform.position;
  if (transform.relativeMatrix && !transform.disableMatrixTransform) {
    position += vec3{*transform.relativeMatrix * vec4{0, 0, 0, 1}};
  }
  return glm::translate(mat4{1.f}, position);
}

void Sprite3D::record(const RenderContext &ctx) {
  if (!visible) return;

  // Billboard sprites re-derive their vertex positions from the camera every frame.
  if (mDirty || mBillboard || mTextureSize != sizeOf(material.texture.get())) {
    rebuildVertices();

    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "Sprite3D.vbo", BufferType::Vertex, BufferUsage::Dynamic, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);

    if (!mIndexBuffer) {
      const auto indexBytes = memory::asBytes(mIndices);
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "Sprite3D.ibo", BufferType::Index, BufferUsage::Static, indexBytes.size()
      );
      mIndexBuffer->update(indexBytes);
    }

    mDirty = false;
  }

  recordIndexed(VertexFormat::Vertex3D, PrimitiveType::TriangleList, *mVertexBuffer, *mIndexBuffer, 6, ctx);
}

void Sprite3D::copy(const RenderObject *src) {
  RenderObject::copy(src);
  if (const auto *spriteSrc = dynamic_cast<const Sprite3D *>(src)) {
    mBillboard = spriteSrc->mBillboard;
    mRects = spriteSrc->mRects;
    mDirty = true;
  }
}

void Sprite3D::sourceRect(const rect rect) {
  mRects.source = rect;
  mDirty = true;
}

void Sprite3D::destinationRect(const rect rect) {
  mRects.setDestination(rect);
  mDirty = true;
}

void Sprite3D::sourceDestRect(const rect r) {
  mRects.source = r;
  mRects.setDestination(r);
  mDirty = true;
}

void Sprite3D::fitTexture(const bool fit) {
  mRects.fitTexture = fit;
  mDirty = true;
}

//*******************************************************************
// QuadBatch2D
//*******************************************************************
Array<Vertex2D, 4> QuadBatch2D::placeQuad(
  const Texture *texture, const irect sourceRect, const rect destinationRect, const mat4 &model, const u8color4 color,
  bool &textureWrap
) {
  // Sprite2D::rebuildVertices, then what sprite2d.glsl does with each vertex before the camera: g_Model * position, and the vertex
  // colour times the object's colour (white vertices there, so the colour alone)
  const vec2 texSize = texture ? vec2{texture->width(), texture->height()} : vec2{1.f, 1.f};

  const vec2 uvMin = vec2{sourceRect.x(), sourceRect.y()} / texSize;
  const vec2 uvMax = vec2{sourceRect.x() + sourceRect.width(), sourceRect.y() + sourceRect.height()} / texSize;

  const vec2 posMin = destinationRect.top_left();
  const vec2 posMax = destinationRect.bottom_right();

  textureWrap = uvMin.x < -0.0001f || uvMin.y < -0.0001f || uvMax.x > 1.0001f || uvMax.y > 1.0001f;

  // g_Model * vec4(x, y, 0, 1), rounded as the compiled shader rounds it: x times the first column fused with y times the second,
  // then the translation added. With any other order a few pixels of a frame come out one step lighter or darker than when the GPU
  // did this (checked on an NVIDIA GTX 1650; another GPU's compiler may differ in the last bit, which nobody can see).
  const auto place = [&](const float x, const float y) {
    vec3 r;
    for (int i = 0; i < 3; ++i)
      r[i] = std::fma(model[0][i], x, model[1][i] * y) + model[3][i];
    return r;
  };
  return {
    Vertex2D{.position = place(posMin.x, posMin.y), .color = color, .texCoord = {uvMin.x, uvMin.y}},
    Vertex2D{.position = place(posMax.x, posMin.y), .color = color, .texCoord = {uvMax.x, uvMin.y}},
    Vertex2D{.position = place(posMin.x, posMax.y), .color = color, .texCoord = {uvMin.x, uvMax.y}},
    Vertex2D{.position = place(posMax.x, posMax.y), .color = color, .texCoord = {uvMax.x, uvMax.y}},
  };
}

void QuadBatch2D::record(const RenderContext &ctx) {
  if (!visible || mVertices.empty()) return;

  // (a render-to-texture pass can draw the same batch again in the same frame: upload once)
  if (mDirty) {
    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "QuadBatch2D.vbo", BufferType::Vertex, BufferUsage::Dynamic, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);
    mDirty = false;
  }

  // The indices never change, only how many of them are drawn: write them for twice the quads when there are more than they cover
  const size_t quads = quadCount();
  if (quads > mIndexedQuads) {
    mIndexedQuads = std::min(std::max(quads, mIndexedQuads * 2), MAX_QUADS);
    Vec<u16> indices(mIndexedQuads * 6);
    for (size_t q = 0; q < mIndexedQuads; ++q) {
      const auto base = static_cast<u16>(q * 4);
      const Array<u16, 6> quad{base, static_cast<u16>(base + 1), static_cast<u16>(base + 2),
                               static_cast<u16>(base + 2), static_cast<u16>(base + 1), static_cast<u16>(base + 3)};
      std::ranges::copy(quad, indices.begin() + static_cast<ptrdiff_t>(q * 6));
    }
    const auto indexBytes = memory::asBytes(indices);
    // (a new buffer rather than update(): growing one copies its old contents, which are about to be replaced anyway)
    mIndexBuffer = std::make_unique<GraphicsBuffer>(
      "QuadBatch2D.ibo", BufferType::Index, BufferUsage::Static, indexBytes.size()
    );
    mIndexBuffer->update(indexBytes);
  }

  recordIndexed(
    VertexFormat::Vertex2D, PrimitiveType::TriangleList, *mVertexBuffer, *mIndexBuffer, static_cast<u32>(quads * 6), ctx
  );
}

//*******************************************************************
// QuadBatchPool
//*******************************************************************
void QuadBatchPool::draw(RenderLayerStack &layers, const Sprite &sprite) {
  bool textureWrap = false;
  const Array<Vertex2D, 4> corners = QuadBatch2D::placeQuad(
    sprite.texture.get(), sprite.sourceRect, sprite.destinationRect, sprite.model, sprite.color, textureWrap
  );

  // Only the batch queued last in that sub-layer can take the quad: whatever was queued after it (a curve laser's body, another
  // object) is drawn between the two
  const SubLayer &sub = layers.subLayer(sprite.layer, sprite.subLayer);
  QuadBatch2D *batch = mUsed > 0 ? mBatches[mUsed - 1].get() : nullptr;
  const bool joins = batch && !sub.queue.empty() && sub.queue.back() == batch && !batch->full() &&
                     batch->material.texture == sprite.texture && batch->material.shader == sprite.shader &&
                     batch->blendMode == sprite.blend && batch->textureWrap == textureWrap &&
                     batch->minFilter == sprite.minFilter && batch->magFilter == sprite.magFilter;
  if (!joins) {
    if (mUsed == mBatches.size()) mBatches.push_back(std::make_unique<QuadBatch2D>());
    batch = mBatches[mUsed++].get();
    batch->clear();
    batch->material.texture = sprite.texture;
    batch->material.shader = sprite.shader;
    batch->blendMode = sprite.blend;
    batch->invertRGB = sprite.blend == BlendMode::ALPHA_INV;
    batch->textureWrap = textureWrap;
    batch->minFilter = sprite.minFilter;
    batch->magFilter = sprite.magFilter;
    batch->mipFilter = TextureFilter::None;
    batch->layer = sprite.layer;
    batch->subLayer = sprite.subLayer;
    layers.enqueue(*batch);
  }
  batch->addQuad(corners);
}

//*******************************************************************
// StripBatch2D
//*******************************************************************
Span<Vertex2D> StripBatch2D::addStrip(const size_t vertexCount) {
  const size_t base = mVertices.size();
  if (!mIndices.empty()) mIndices.push_back(RESTART);
  for (size_t i = 0; i < vertexCount; ++i)
    mIndices.push_back(static_cast<u16>(base + i));

  mVertices.resize(base + vertexCount);
  mDirty = true;
  return Span<Vertex2D>{mVertices}.subspan(base, vertexCount);
}

void StripBatch2D::record(const RenderContext &ctx) {
  if (!visible || mVertices.empty()) return;

  // (a render-to-texture pass can draw the same batch again in the same frame: upload once)
  if (mDirty) {
    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "StripBatch2D.vbo", BufferType::Vertex, BufferUsage::Dynamic, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);

    const auto indexBytes = memory::asBytes(mIndices);
    if (!mIndexBuffer) {
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "StripBatch2D.ibo", BufferType::Index, BufferUsage::Dynamic, indexBytes.size()
      );
    }
    mIndexBuffer->update(indexBytes);
    mDirty = false;
  }

  // Only for this draw: another object's 16-bit indices may use 0xFFFF as an ordinary index
  glEnable(GL_PRIMITIVE_RESTART_FIXED_INDEX);
  recordIndexed(
    VertexFormat::Vertex2D, PrimitiveType::TriangleStrip, *mVertexBuffer, *mIndexBuffer,
    static_cast<u32>(mIndices.size()), ctx
  );
  glDisable(GL_PRIMITIVE_RESTART_FIXED_INDEX);
}

//*******************************************************************
// StripBatchPool
//*******************************************************************
Span<Vertex2D> StripBatchPool::draw(RenderLayerStack &layers, const Strip &strip, const size_t vertexCount) {
  if (vertexCount == 0 || vertexCount > StripBatch2D::MAX_VERTICES) return {};

  // Only the batch queued last in that sub-layer can take the strip: whatever was queued after it is drawn between the two
  const SubLayer &sub = layers.subLayer(strip.layer, strip.subLayer);
  StripBatch2D *batch = mUsed > 0 ? mBatches[mUsed - 1].get() : nullptr;
  const bool joins = batch && !sub.queue.empty() && sub.queue.back() == batch && batch->fits(vertexCount) &&
                     batch->material.texture == strip.texture && batch->material.shader == strip.shader &&
                     batch->blendMode == strip.blend && batch->minFilter == strip.minFilter &&
                     batch->magFilter == strip.magFilter && batch->color == strip.color;
  if (!joins) {
    if (mUsed == mBatches.size()) mBatches.push_back(std::make_unique<StripBatch2D>());
    batch = mBatches[mUsed++].get();
    batch->clear();
    batch->material.texture = strip.texture;
    batch->material.shader = strip.shader;
    batch->color = strip.color;
    batch->blendMode = strip.blend;
    batch->invertRGB = strip.blend == BlendMode::ALPHA_INV;
    batch->cullMode = CullMode::NONE;
    batch->depthTest = false;
    batch->depthWrite = false;
    batch->minFilter = strip.minFilter;
    batch->magFilter = strip.magFilter;
    batch->mipFilter = TextureFilter::None;
    batch->layer = strip.layer;
    batch->subLayer = strip.subLayer;
    layers.enqueue(*batch);
  }
  return batch->addStrip(vertexCount);
}

//*******************************************************************
// SpriteList2D
//*******************************************************************
SpriteList2D::SpriteList2D(const size_t maxSprites) : mMaxSprites{maxSprites} {
  mVertices.resize(maxSprites * 4);
  mIndices.resize(maxSprites * 6);
}

void SpriteList2D::appendQuad(const Array<Vertex2D, 4> &verts) {
  if (mCurrentSpriteCount >= mMaxSprites) return;

  const size_t vBase = mCurrentSpriteCount * 4;
  const size_t iBase = mCurrentSpriteCount * 6;

  for (size_t i = 0; i < 4; ++i)
    mVertices[vBase + i] = verts[i];

  mIndices[iBase + 0] = static_cast<u16>(vBase + 0);
  mIndices[iBase + 1] = static_cast<u16>(vBase + 1);
  mIndices[iBase + 2] = static_cast<u16>(vBase + 2);
  mIndices[iBase + 3] = static_cast<u16>(vBase + 2);
  mIndices[iBase + 4] = static_cast<u16>(vBase + 1);
  mIndices[iBase + 5] = static_cast<u16>(vBase + 3);

  ++mCurrentSpriteCount;
  mDirty = true;
}

void SpriteList2D::addSprite(const vec3 localPosition, const float localAngleZ, const vec3 localScale) {
  const vec2 texSize = material.texture ? vec2{material.texture->width(), material.texture->height()} : vec2{1.f, 1.f};
  const rect source = mRects.sourceOn(material.texture.get());
  const rect destination = mRects.destinationOn(material.texture.get());

  const vec2 uvMin = vec2{source.x(), source.y()} / texSize;
  const vec2 uvMax = vec2{source.x() + source.width(), source.y() + source.height()} / texSize;

  const vec2 posMin = destination.top_left();
  const vec2 posMax = destination.bottom_right();

  const float c = std::cos(localAngleZ);
  const float s = std::sin(localAngleZ);
  const vec2 scale2{localScale.x, localScale.y};
  const vec2 translate2{localPosition.x, localPosition.y};

  const auto transformCorner = [&](const vec2 local) {
    const vec2 scaled = local * scale2;
    const vec2 rotated{scaled.x * c - scaled.y * s, scaled.x * s + scaled.y * c};
    return vec3{rotated + translate2, localPosition.z};
  };

  const Array<Vertex2D, 4> quad{
    Vertex2D{.position = transformCorner(posMin), .color = mVertexColor, .texCoord = {uvMin.x, uvMin.y}},
    Vertex2D{.position = transformCorner({posMax.x, posMin.y}), .color = mVertexColor, .texCoord = {uvMax.x, uvMin.y}},
    Vertex2D{.position = transformCorner({posMin.x, posMax.y}), .color = mVertexColor, .texCoord = {uvMin.x, uvMax.y}},
    Vertex2D{.position = transformCorner(posMax), .color = mVertexColor, .texCoord = {uvMax.x, uvMax.y}},
  };

  appendQuad(quad);
}

void SpriteList2D::clear() {
  mCurrentSpriteCount = 0;
  mClosed = false;
  mDirty = true;
}

void SpriteList2D::destinationCenter() { mRects.center(); }

void SpriteList2D::record(const RenderContext &ctx) {
  if (!visible || mCurrentSpriteCount == 0) return;

  if (mDirty) {
    const ReadOnlySpan<byte> vertexBytes{reinterpret_cast<const byte *>(mVertices.data()),
                                         mCurrentSpriteCount * 4 * sizeof(Vertex2D)};
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "SpriteList2D.vbo",
        BufferType::Vertex,
        BufferUsage::Dynamic,
        mVertices.size() * sizeof(Vertex2D)
      );
    }
    mVertexBuffer->update(vertexBytes);

    const ReadOnlySpan<byte> indexBytes{reinterpret_cast<const byte *>(mIndices.data()),
                                        mCurrentSpriteCount * 6 * sizeof(u16)};
    if (!mIndexBuffer) {
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "SpriteList2D.ibo",
        BufferType::Index,
        BufferUsage::Dynamic,
        mIndices.size() * sizeof(u16)
      );
    }
    mIndexBuffer->update(indexBytes);

    mDirty = false;
  }

  recordIndexed(
    VertexFormat::Vertex2D,
    PrimitiveType::TriangleList,
    *mVertexBuffer,
    *mIndexBuffer,
    static_cast<u32>(mCurrentSpriteCount * 6),
    ctx
  );

  if (mAutoClear) clear();
}

void SpriteList2D::copy(const RenderObject *src) {
  RenderObject::copy(src);
  if (const auto *listSrc = dynamic_cast<const SpriteList2D *>(src)) {
    mRects = listSrc->mRects;
    mVertexColor = listSrc->mVertexColor;
    mAutoClear = listSrc->mAutoClear;
    // Sprite data itself is not copied - CloneObject reuses the state (rect/color/max
    // capacity) but starts with an empty batch, matching the legacy CleanUp-on-clone
    // behavior of the D3D9 SpriteList2D.
  }
}

//*******************************************************************
// ParticleList2D
//*******************************************************************
void ParticleList2D::rebuildVertices() {
  const vec2 texSize = material.texture ? vec2{material.texture->width(), material.texture->height()} : vec2{1.f, 1.f};

  const vec2 uvMin = vec2{mSourceRect.x(), mSourceRect.y()} / texSize;
  const vec2 uvMax = vec2{mSourceRect.x() + mSourceRect.width(), mSourceRect.y() + mSourceRect.height()} / texSize;

  const vec2 posMin = mDestinationRect.top_left();
  const vec2 posMax = mDestinationRect.bottom_right();

  static constexpr u8color4 white{255, 255, 255, 255};

  mVertices[0] = {.position = {posMin.x, posMin.y, 0.f}, .color = white, .texCoord = {uvMin.x, uvMin.y}};
  mVertices[1] = {.position = {posMax.x, posMin.y, 0.f}, .color = white, .texCoord = {uvMax.x, uvMin.y}};
  mVertices[2] = {.position = {posMin.x, posMax.y, 0.f}, .color = white, .texCoord = {uvMin.x, uvMax.y}};
  mVertices[3] = {.position = {posMax.x, posMax.y, 0.f}, .color = white, .texCoord = {uvMax.x, uvMax.y}};
}

void ParticleList2D::uploadIfDirty() {
  if (mVertexDirty) {
    rebuildVertices();

    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList2D.vbo", BufferType::Vertex, BufferUsage::Static, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);

    if (!mIndexBuffer) {
      const auto indexBytes = memory::asBytes(mIndices);
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList2D.ibo", BufferType::Index, BufferUsage::Static, indexBytes.size()
      );
      mIndexBuffer->update(indexBytes);
    }

    mVertexDirty = false;
  }

  if (mInstanceDirty && !mInstances.empty()) {
    const auto instanceBytes = memory::asBytes(mInstances);
    if (!mInstanceBuffer) {
      mInstanceBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList2D.instances", BufferType::Vertex, BufferUsage::Dynamic, instanceBytes.size()
      );
    }
    mInstanceBuffer->update(instanceBytes);
    mInstanceDirty = false;
  }
}

void ParticleList2D::record(const RenderContext &ctx) {
  if (!visible || mInstances.empty()) {
    // The instances are what the script added since the last frame: not drawn, they are not kept for the next one either
    clearInstances();
    return;
  }

  uploadIfDirty();

  recordIndexed(
    VertexFormat::Vertex2DInstanced,
    PrimitiveType::TriangleList,
    *mVertexBuffer,
    *mIndexBuffer,
    6,
    ctx,
    mInstanceBuffer.get(),
    static_cast<u32>(mInstances.size())
  );

  // The script submits its instances anew every frame (the old ObjParticleList_AddInstance): this frame's are drawn, so forget them
  clearInstances();
}

void ParticleList2D::copy(const RenderObject *src) {
  RenderObject::copy(src);
  if (const auto *particleSrc = dynamic_cast<const ParticleList2D *>(src)) {
    mSourceRect = particleSrc->mSourceRect;
    mDestinationRect = particleSrc->mDestinationRect;
    mVertexDirty = true;
    // Instances themselves are not copied, matching ParticleList3D and the legacy
    // CopyParticle behavior of starting a clone with an empty instance list.
  }
}

void ParticleList2D::sourceRect(const rect rect) {
  mSourceRect = rect;
  mVertexDirty = true;
}

void ParticleList2D::destinationRect(const rect rect) {
  mDestinationRect = rect;
  mVertexDirty = true;
}

void ParticleList2D::clearInstances() {
  mInstances.clear();
  mInstanceDirty = true;
}

void ParticleList2D::addInstance(const InstanceData &instance) {
  mInstances.push_back(instance);
  mInstanceDirty = true;
}

//*******************************************************************
// ParticleList3D
//*******************************************************************
void ParticleList3D::rebuildVertices() {
  const vec2 texSize = material.texture ? vec2{material.texture->width(), material.texture->height()} : vec2{1.f, 1.f};

  const vec2 uvMin = vec2{mSourceRect.x(), mSourceRect.y()} / texSize;
  const vec2 uvMax = vec2{mSourceRect.x() + mSourceRect.width(), mSourceRect.y() + mSourceRect.height()} / texSize;

  vec3 right{1, 0, 0};
  vec3 up{0, 1, 0};
  vec3 normal{0, 0, 1};

  if (mBillboard) {
    const mat4 &viewT = engine().graphics().camera()->viewTransposedMatrix();
    right = vec3{viewT[0]};
    up = vec3{viewT[1]};
    normal = vec3{viewT[2]};
  }

  const vec2 halfSize = vec2{mDestinationRect.width(), mDestinationRect.height()} / 2.f;
  const vec2 center = mDestinationRect.center();
  const vec3 originOffset = right * center.x - up * center.y;

  static constexpr u8color4 white{255, 255, 255, 255};

  const vec3 tl = originOffset + right * -halfSize.x + up * halfSize.y;
  const vec3 tr = originOffset + right * halfSize.x + up * halfSize.y;
  const vec3 bl = originOffset + right * -halfSize.x + up * -halfSize.y;
  const vec3 br = originOffset + right * halfSize.x + up * -halfSize.y;

  mVertices[0] = {.position = tl, .color = white, .texCoord = {uvMin.x, uvMin.y}, .normal = normal};
  mVertices[1] = {.position = tr, .color = white, .texCoord = {uvMax.x, uvMin.y}, .normal = normal};
  mVertices[2] = {.position = bl, .color = white, .texCoord = {uvMin.x, uvMax.y}, .normal = normal};
  mVertices[3] = {.position = br, .color = white, .texCoord = {uvMax.x, uvMax.y}, .normal = normal};
}

void ParticleList3D::uploadIfDirty() {
  if (mVertexDirty || mBillboard) {
    rebuildVertices();

    const auto vertexBytes = memory::asBytes(mVertices);
    if (!mVertexBuffer) {
      mVertexBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList3D.vbo", BufferType::Vertex, BufferUsage::Dynamic, vertexBytes.size()
      );
    }
    mVertexBuffer->update(vertexBytes);

    if (!mIndexBuffer) {
      const auto indexBytes = memory::asBytes(mIndices);
      mIndexBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList3D.ibo", BufferType::Index, BufferUsage::Static, indexBytes.size()
      );
      mIndexBuffer->update(indexBytes);
    }

    mVertexDirty = false;
  }

  if (mInstanceDirty && !mInstances.empty()) {
    const auto instanceBytes = memory::asBytes(mInstances);
    if (!mInstanceBuffer) {
      mInstanceBuffer = std::make_unique<GraphicsBuffer>(
        "ParticleList3D.instances", BufferType::Vertex, BufferUsage::Dynamic, instanceBytes.size()
      );
    }
    mInstanceBuffer->update(instanceBytes);
    mInstanceDirty = false;
  }
}

void ParticleList3D::record(const RenderContext &ctx) {
  if (!visible || mInstances.empty()) {
    // The instances are what the script added since the last frame: not drawn, they are not kept for the next one either
    clearInstances();
    return;
  }

  uploadIfDirty();

  recordIndexed(
    VertexFormat::Vertex3DInstanced,
    PrimitiveType::TriangleList,
    *mVertexBuffer,
    *mIndexBuffer,
    6,
    ctx,
    mInstanceBuffer.get(),
    static_cast<u32>(mInstances.size())
  );

  // The script submits its instances anew every frame (the old ObjParticleList_AddInstance): this frame's are drawn, so forget them
  clearInstances();
}

void ParticleList3D::copy(const RenderObject *src) {
  RenderObject::copy(src);
  if (const auto *particleSrc = dynamic_cast<const ParticleList3D *>(src)) {
    mBillboard = particleSrc->mBillboard;
    mSourceRect = particleSrc->mSourceRect;
    mDestinationRect = particleSrc->mDestinationRect;
    mVertexDirty = true;
  }
}

void ParticleList3D::sourceRect(const rect rect) {
  mSourceRect = rect;
  mVertexDirty = true;
}

void ParticleList3D::destinationRect(const rect rect) {
  mDestinationRect = rect;
  mVertexDirty = true;
}

void ParticleList3D::clearInstances() {
  mInstances.clear();
  mInstanceDirty = true;
}

void ParticleList3D::addInstance(const InstanceData &instance) {
  mInstances.push_back(instance);
  mInstanceDirty = true;
}
