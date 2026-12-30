#include "danmakufu/graphics/Texture.hpp"

#include "danmakufu/core/Sync.hpp"

#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/graphics/Graphics.hpp"

#include "danmakufu/Engine.hpp"

using namespace danmakufu;

Texture::~Texture() = default; // gl::Texture/gl::Framebuffer handles release themselves

usize Texture::resourceSize() const {
  size_t totalPixels = mWidth * mHeight;
  // Account for mipmaps: sum of (W/2^n * H/2^n)
  if (mMipLevels > 1) {
    u32 w = mWidth;
    u32 h = mHeight;
    for (u32 i = 1; i < mMipLevels; ++i) {
      w = std::max(1U, w / 2);
      h = std::max(1U, h / 2);
      totalPixels += w * h;
    }
  }

  return totalPixels * 4;
}

void Texture::updateRegion(const u32 x, const u32 y, const u32 width, const u32 height, const u8 *rgbaPixels) const {
  if (!mTexture || !rgbaPixels || width == 0 || height == 0) return;
  if (x + width > mWidth || y + height > mHeight) return;
  glTextureSubImage2D(
    mTexture.get(), 0, static_cast<GLint>(x), static_cast<GLint>(y), static_cast<GLsizei>(width),
    static_cast<GLsizei>(height), GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels
  );
}

//****************************************************************************
// Texture
//****************************************************************************
bool Texture::Loader::loadInBackground() {
  if (!mStream) return true;

  Option<DecodedImage> image = decodeImage(*mStream, name());
  if (!image) return false;
  mImage = MOVE(*image);
  return true;
}

bool Texture::Loader::finalizeStepOnMainThread() {
  const u32 width = mImage.width, height = mImage.height;
  if (mUploadedRows == 0) create();
  if (mUploadedRows >= height) return false;

  const usize rowBytes = static_cast<usize>(width) * 4;
  const u32 rows = static_cast<u32>(std::clamp<usize>(UPLOAD_BYTES / rowBytes, 1, height - mUploadedRows));
  glTextureSubImage2D(
    asset().mTexture.get(), 0, 0, static_cast<GLint>(mUploadedRows), static_cast<GLsizei>(width), static_cast<GLsizei>(rows),
    GL_RGBA, GL_UNSIGNED_BYTE, mImage.pixels.data() + mUploadedRows * rowBytes
  );
  mUploadedRows += rows;
  return mUploadedRows < height;
}

void Texture::Loader::create() {
  const u32 width = mImage.width, height = mImage.height;
  asset().mType = TextureType::TEXTURE;
  asset().mWidth = width;
  asset().mHeight = height;
  asset().mMipLevels = mGenerateMipmap ? static_cast<u32>(std::bit_width(std::max(width, height))) : 1;

  GLuint id = 0;
  glCreateTextures(GL_TEXTURE_2D, 1, &id);
  asset().mTexture.reset(id);

  glObjectLabel(GL_TEXTURE, id, static_cast<GLsizei>(asset().name().size()), asset().name().c_str());
  glTextureStorage2D(id, static_cast<GLsizei>(asset().mMipLevels), GL_RGBA8, width, height);
}

bool Texture::Loader::finalizeOnMainThread() {
  if (asset().mMipLevels > 1) glGenerateTextureMipmap(asset().mTexture.get());

  mImage = {};
  return true;
}

bool Texture::PixelLoader::finalizeOnMainThread() {
  asset().mType = TextureType::TEXTURE;
  asset().mWidth = mWidth;
  asset().mHeight = mHeight;
  asset().mMipLevels = 1;

  GLuint id = 0;
  glCreateTextures(GL_TEXTURE_2D, 1, &id);
  asset().mTexture.reset(id);

  glObjectLabel(GL_TEXTURE, id, static_cast<GLsizei>(asset().name().size()), asset().name().c_str());
  glTextureStorage2D(id, 1, GL_RGBA8, mWidth, mHeight);
  glTextureSubImage2D(id, 0, 0, 0, mWidth, mHeight, GL_RGBA, GL_UNSIGNED_BYTE, mPixels.data());

  return true;
}

bool Texture::RenderTargetLoader::loadInBackground() { return true; }

bool Texture::RenderTargetLoader::finalizeOnMainThread() {
  asset().mType = TextureType::RENDER_TARGET;
  asset().mWidth = mWidth;
  asset().mHeight = mHeight;
  asset().mMipLevels = 1;

  // 1. Colour texture
  GLuint colorId = 0;
  glCreateTextures(GL_TEXTURE_2D, 1, &colorId);
  asset().mTexture.reset(colorId);
  glObjectLabel(GL_TEXTURE, colorId, static_cast<GLsizei>(asset().name().size()), asset().name().c_str());
  glTextureStorage2D(colorId, 1, GL_RGBA8, mWidth, mHeight);
  glTextureParameteri(colorId, GL_TEXTURE_MAX_LEVEL, 0); // a single level: never sample a mip chain that isn't there

  // 2. Depth texture, if requested
  GLuint depthId = 0;
  if (mIncludeDepth) {
    glCreateTextures(GL_TEXTURE_2D, 1, &depthId);
    asset().mDepthTexture.reset(depthId);
    glTextureStorage2D(depthId, 1, GL_DEPTH_COMPONENT24, mWidth, mHeight);
  } else {
    asset().mDepthTexture.reset();
  }

  // 3. Framebuffer
  GLuint fboId = 0;
  glCreateFramebuffers(1, &fboId);
  asset().mFramebuffer.reset(fboId);
  glNamedFramebufferTexture(fboId, GL_COLOR_ATTACHMENT0, colorId, 0);
  if (depthId != 0) glNamedFramebufferTexture(fboId, GL_DEPTH_ATTACHMENT, depthId, 0);
  glNamedFramebufferDrawBuffer(fboId, GL_COLOR_ATTACHMENT0);

  if (const GLenum status = glCheckNamedFramebufferStatus(fboId, GL_FRAMEBUFFER); status != GL_FRAMEBUFFER_COMPLETE) {
    DNH_LOG_ERROR("Failed to create render target [{}]: framebuffer incomplete (0x{:x})", asset().name(), status);
    return false;
  }

  // 4. Optional multisampled twin (MSAA): same attachments, but backed by multisample textures.
  // Falls back to the single-sampled FBO when the driver can't do the requested count.
  asset().mSamples = 0;
  if (mSamples > 1) {
    GLint maxColor = 0, maxDepth = 0;
    glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES, &maxColor);
    glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES, &maxDepth);
    const GLint limit = mIncludeDepth ? std::min(maxColor, maxDepth) : maxColor;
    const auto samples = static_cast<GLsizei>(std::min<GLint>(static_cast<GLint>(mSamples), limit));

    if (samples > 1) {
      GLuint msColor = 0;
      glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &msColor);
      asset().mMsColor.reset(msColor);
      glTextureStorage2DMultisample(msColor, samples, GL_RGBA8, mWidth, mHeight, GL_TRUE);

      GLuint msDepth = 0;
      if (mIncludeDepth) {
        glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &msDepth);
        asset().mMsDepth.reset(msDepth);
        glTextureStorage2DMultisample(msDepth, samples, GL_DEPTH_COMPONENT24, mWidth, mHeight, GL_TRUE);
      }

      GLuint msFbo = 0;
      glCreateFramebuffers(1, &msFbo);
      asset().mMsFramebuffer.reset(msFbo);
      glNamedFramebufferTexture(msFbo, GL_COLOR_ATTACHMENT0, msColor, 0);
      if (msDepth != 0) glNamedFramebufferTexture(msFbo, GL_DEPTH_ATTACHMENT, msDepth, 0);
      glNamedFramebufferDrawBuffer(msFbo, GL_COLOR_ATTACHMENT0);

      if (glCheckNamedFramebufferStatus(msFbo, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        asset().mSamples = static_cast<u32>(samples);
      } else {
        DNH_LOG_WARNING("Render target [{}]: {}x MSAA framebuffer incomplete, using no MSAA", asset().name(), samples);
        asset().mMsFramebuffer.reset();
        asset().mMsColor.reset();
        asset().mMsDepth.reset();
      }
    }
  }

  return true;
}

void Texture::resolve() const {
  if (!mMsFramebuffer) return;

  const GLbitfield mask = GL_COLOR_BUFFER_BIT | (mDepthTexture && mMsDepth ? GL_DEPTH_BUFFER_BIT : 0);
  glBlitNamedFramebuffer(
    mMsFramebuffer.get(), mFramebuffer.get(), 0, 0, static_cast<GLint>(mWidth), static_cast<GLint>(mHeight), 0, 0,
    static_cast<GLint>(mWidth), static_cast<GLint>(mHeight), mask, GL_NEAREST
  );
}

//****************************************************************************
// TextureManager
//****************************************************************************
const String TextureManager::TARGET_TRANSITION = "__RENDERTARGET_TRANSITION__";

TextureManager::TextureManager(tf::Executor &executor) : AssetManager{"Texture", executor} {
  createRenderTarget(TARGET_TRANSITION);

  mInfoPanel = std::make_shared<AssetInfoPanel<Texture>>("Texture", *this, infoColumns());
}

TextureManager &TextureManager::instance() { return engine().graphics().assets().textures(); }

Rc<Texture> TextureManager::createFromFile(const String &path, const bool genMipmap) {
  Rc<Texture> tex = getOrCreateFromFile<Texture::Loader>(path, genMipmap);
  assert(!tex || tex->type() == TextureType::TEXTURE); // Should not already exist as a render target
  return tex;
}

Rc<Texture> TextureManager::createFromFileAsync(const String &path, const bool genMipmap) {
  return getOrCreateFromFileAsync<Texture::Loader>(path, genMipmap);
}

Rc<Texture>
TextureManager::createRenderTarget(
  const String &name, u32 width, u32 height, const bool includeDepth, const u32 samples
) {
  // 0 means "the render resolution" - glTextureStorage2D rejects zero-sized textures.
  const u32 requestedWidth = width, requestedHeight = height;
  if (width == 0U) width = engine().graphics().renderWidth();
  if (height == 0U) height = engine().graphics().renderHeight();

  Rc<Texture> tex = getOrCreate<Texture::RenderTargetLoader>(name, width, height, includeDepth, samples);

  if (tex && tex->type() != TextureType::RENDER_TARGET) {
    DNH_LOG_ERROR("TextureManager: [{}] already exists as a non-render-target texture", name);
  } else if (tex && requestedWidth != 0 && requestedHeight != 0 && (tex->width() != width || tex->height() != height)) {
    // Reachable and benign: TARGET_TRANSITION and the reserved targets are first created
    // with width=height=0 (sized later to the render resolution), so a later explicit-size
    // request against an already-cached 0x0-requested-but-really-sized entry can disagree
    // with the caller's expectation. Not fatal - just tell the caller they got the
    // existing target's real size, not the one they asked for.
    DNH_LOG_WARNING(
      "TextureManager: render target [{}] requested at {}x{} but the cached target is {}x{}",
      name,
      width,
      height,
      tex->width(),
      tex->height()
    );
  }

  return tex;
}

Rc<Texture> TextureManager::createFromPixels(const String &name, const u32 width, const u32 height, Vec<u8> pixels) {
  return getOrCreate<Texture::PixelLoader>(name, width, height, MOVE(pixels));
}

Rc<Texture>
TextureManager::createAnonymousFromPixels(String debugName, const u32 width, const u32 height, Vec<u8> pixels) {
  // Deliberately bypasses getOrCreate()/the name->asset cache: callers with a
  // high-cardinality or one-shot name (e.g. one texture per rendered glyph, see
  // text/GlyphAtlas.cpp) would otherwise grow mCache by one dead entry per call, since
  // nothing else ever looks the name back up. The caller is the only owner.
  Rc<Texture> asset = std::make_shared<Texture>(MOVE(debugName));
  Texture::PixelLoader loader(asset, width, height, MOVE(pixels));
  if (!loader.load() || !loader.finalize()) {
    DNH_LOG_ERROR("Failed to create anonymous texture from pixels [{}]", asset->name());
  }
  return asset;
}

Rc<Texture> TextureManager::createAnonymousEmpty(String debugName, const u32 width, const u32 height) {
  Vec<u8> pixels(static_cast<usize>(width) * height * 4, 0);
  return createAnonymousFromPixels(MOVE(debugName), width, height, MOVE(pixels));
}

Rc<Texture> TextureManager::createFromStream(const String &name, const Rc<Stream> &stream, const bool genMipmap) {
  Rc<Texture> tex = getOrCreate<Texture::Loader>(name, stream, genMipmap);
  assert(!tex || tex->type() == TextureType::TEXTURE);
  return tex;
}

Rc<Texture> TextureManager::createFromImage(const String &name, DecodedImage image, const bool genMipmap) {
  return getOrCreate<Texture::Loader>(name, MOVE(image), genMipmap);
}

Rc<Texture>
TextureManager::createFromStreamAsync(const String &name, const Rc<Stream> &stream, const bool genMipmap) {
  return getOrCreateAsync<Texture::Loader>(name, stream, genMipmap);
}

Rc<Texture> TextureManager::createFromImageAsync(const String &name, DecodedImage image, const bool genMipmap) {
  return getOrCreateLater<Texture::Loader>(name, MOVE(image), genMipmap);
}

String TextureManager::reservedRenderTargetName(int index) {
  return std::format("__RESERVED_RENDER_TARGET__{}", index);
}

void TextureManager::initializeBackBuffers() {
  Graphics &graphics = engine().graphics();

  // Render targets are sized exactly to the internal game resolution (no power-of-two
  // padding) - RenderLayerStack's three layer targets are sized identically so the
  // seed/composite blits between them and the accumulator are always pixel-1:1. The final
  // display pass (FrameRenderer::drawDisplay) is what scales this up to the window/swapchain.
  const uvec2 renderSize = graphics.renderSize();

  const Rc<Texture> primary = createRenderTarget("__PRIMARY_BACKSURFACE__", renderSize.x, renderSize.y);
  if (!primary || primary->state() != AssetState::Ready) {
    throw Exception("TextureManager: Failed to create primary back surface render target.");
  }
  graphics.defaultBackBufferRenderTarget(primary);

  const Rc<Texture> secondary = createRenderTarget("__SECONDARY_BACKSURFACE__", renderSize.x, renderSize.y);
  if (!secondary || secondary->state() != AssetState::Ready) {
    throw Exception("TextureManager: Failed to create secondary backbuffer.");
  }
  graphics.secondaryRenderTarget(secondary);

  for (int i = 0; i < MAX_RESERVED_RENDERTARGET; ++i) {
    const String name = reservedRenderTargetName(i);
    const Rc<Texture> target = createRenderTarget(name, renderSize.x, renderSize.y);

    if (!target || target->state() != AssetState::Ready) {
      throw Exception(std::format("TextureManager: Failed to create reserved render target {}.", i));
    }
  }
}

//****************************************************************************
// TextureManager info panel columns
//****************************************************************************
Vec<AssetColumn<Texture>> TextureManager::infoColumns() {
  Vec<AssetColumn<Texture>> columns;
  columns.reserve(7);

  // NOTE: every AssetColumn field is spelled out explicitly below, even ones left at their
  // default - this build's GCC (16.1.0) fails to compile a designated-initializer list
  // that *skips* a middle field (falling back to its default member initializer) when the
  // aggregate is a push_back() argument, e.g. `.header = ..., .width = ..., .tooltip =
  // ...` (skipping `stretch`/`defaultSort` in between) rejected with "no matching function
  // for call to push_back(<brace-enclosed initializer list>)". Spelling every field avoids
  // relying on that skip-with-default path entirely.
  columns.push_back(
    {
      .header = "Address",
      .width = 0.f,
      .stretch = true,
      .defaultSort = true,
      .tooltip = false,
      .text = [](const Rc<Texture> &t) { return std::format("{}", static_cast<void *>(t.get())); },
      .order = [](const Rc<Texture> &a, const Rc<Texture> &b) { return a.get() <=> b.get(); },
    }
  );
  columns.push_back(
    {
      .header = "Name",
      .width = 160.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = true,
      .text = [](const Rc<Texture> &t) { return String{Path::fileName(t->name())}; },
      .order = [](
                 const Rc<Texture> &a, const Rc<Texture> &b
               ) { return Path::fileName(a->name()) <=> Path::fileName(b->name()); },
    }
  );
  columns.push_back(
    {
      .header = "Path",
      .width = 200.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = true,
      .text = [](const Rc<Texture> &t) { return t->name(); },
      .order = [](const Rc<Texture> &a, const Rc<Texture> &b) { return a->name() <=> b->name(); },
    }
  );
  columns.push_back(
    {
      .header = "Uses",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<Texture> &t) { return std::to_string(t.use_count() - 1); },
      .order = [](const Rc<Texture> &a, const Rc<Texture> &b) { return a.use_count() <=> b.use_count(); },
    }
  );
  columns.push_back(
    {
      .header = "Width",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<Texture> &t) { return std::to_string(t->width()); },
      .order = nullptr,
    }
  );
  columns.push_back(
    {
      .header = "Height",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<Texture> &t) { return std::to_string(t->height()); },
      .order = nullptr,
    }
  );
  columns.push_back(
    {
      .header = "Size",
      .width = 100.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<Texture> &t) { return std::to_string(t->resourceSize()); },
      .order = [](const Rc<Texture> &a, const Rc<Texture> &b) { return a->resourceSize() <=> b->resourceSize(); },
    }
  );

  return columns;
}
