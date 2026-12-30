#pragma once

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Macros.hpp"
#include "danmakufu/debug_ui/AssetInfoPanel.hpp"
#include "danmakufu/assets/AssetManager.hpp"
#include "danmakufu/file/FileManager.hpp"
#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/ImageDecode.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/Engine.hpp"

namespace danmakufu {
class AssetRegistry;

enum class TextureType : u8 { TEXTURE, RENDER_TARGET };

//****************************************************************************
// Texture
//	2D RGBA8 GL texture. Pixel rows are stored top-row-first (row 0 = top of the image) and
//	render targets are drawn with a top-left clip origin (see GLState), so v = 0 is always the
//	top edge - the same convention the engine's UVs and matrices were authored for.
//****************************************************************************
class Texture final : public Asset {
public:
  class Loader;
  class RenderTargetLoader;
  class PixelLoader;

  explicit Texture(const String &name) : Asset{name} {}

  ~Texture() override;

  // --- Logic ---
  // GL texture name of the colour image. Bind to a unit with glBindTextureUnit.
  [[nodiscard]] GLuint handle() const { return mTexture.get(); }

  [[nodiscard]] bool hasDepth() const { return static_cast<bool>(mDepthTexture); }

  // Render targets only: FBO with this texture as colour attachment 0 (and the depth texture, if
  // any, as the depth attachment). 0 for plain textures.
  [[nodiscard]] GLuint framebuffer() const { return mFramebuffer.get(); }

  // Multisampled render targets only (samples() > 1): a second FBO backed by multisample textures.
  // Draw into this one, then resolve() into the plain framebuffer() so the colour texture can be
  // sampled by later passes. 0 / 0 when the target is single-sampled.
  [[nodiscard]] GLuint msaaFramebuffer() const { return mMsFramebuffer.get(); }

  [[nodiscard]] GETTER(samples, mSamples);

  // Resolves the multisample buffers (colour, plus depth when present) into framebuffer().
  void resolve() const;

  [[nodiscard]] GETTER(size, (uvec2{mWidth, mHeight}));

  [[nodiscard]] GETTER(width, mWidth);

  [[nodiscard]] GETTER(height, mHeight);

  [[nodiscard]] GETTER(type, mType);

  [[nodiscard]] usize resourceSize() const;

  // Uploads a tightly-packed RGBA8 sub-rectangle into this texture (for dynamic glyph atlases).
  void updateRegion(u32 x, u32 y, u32 width, u32 height, const u8 *rgbaPixels) const;

private:
  TextureType mType{TextureType::TEXTURE};

  gl::Texture mTexture;
  gl::Texture mDepthTexture;    // Only for render targets - depth buffer
  gl::Framebuffer mFramebuffer; // Only for render targets

  gl::Texture mMsColor;            // Only for multisampled render targets
  gl::Texture mMsDepth;
  gl::Framebuffer mMsFramebuffer;
  u32 mSamples = 0;

  u32 mWidth = 0;
  u32 mHeight = 0;
  u32 mMipLevels = 1;
};

class Texture::Loader : public AssetLoader<Texture> {
public:
  explicit Loader(const Rc<Texture> &asset, const Rc<Stream> &stream, const bool generateMipmap)
      : AssetLoader{asset}, mStream{stream}, mGenerateMipmap{generateMipmap} {}

  // Of a picture that is decoded already
  explicit Loader(const Rc<Texture> &asset, DecodedImage image, const bool generateMipmap)
      : AssetLoader{asset}, mGenerateMipmap{generateMipmap}, mImage{MOVE(image)} {}

  // loadInBackground() is pure CPU (image decode + conversion to tightly-packed RGBA8); every GL
  // call happens in finalizeOnMainThread() on the context thread.
  static constexpr bool kBackgroundSafe = true;

private:
  Rc<Stream> mStream; // null: mImage was given
  bool mGenerateMipmap;
  DecodedImage mImage; // Only used during loading, released after finalization
  u32 mUploadedRows{0};

  // How much of a picture is sent to the GPU at a time: a fraction of the time a frame gives to it (AssetManager::kFinalizeBudget)
  static constexpr usize UPLOAD_BYTES = 2 * 1024 * 1024;

  void create(); // the texture, with nothing in it yet

protected:
  bool loadInBackground() override;

  bool finalizeStepOnMainThread() override; // sends the next rows of the picture

  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: No fallback method for textures (yet), just log the error
    DNH_LOG_ERROR("Failed to load texture [{}]", name());
  }
};

class Texture::PixelLoader : public AssetLoader<Texture> {
public:
  explicit PixelLoader(const Rc<Texture> &asset, const u32 width, const u32 height, Vec<u8> pixels)
      : AssetLoader{asset}, mWidth{width}, mHeight{height}, mPixels{MOVE(pixels)} {}

protected:
  bool loadInBackground() override { return true; }

  bool finalizeOnMainThread() override;

  void fallback() override { DNH_LOG_ERROR("Failed to create texture from pixels [{}]", name()); }

private:
  u32 mWidth;
  u32 mHeight;
  Vec<u8> mPixels;
};

class Texture::RenderTargetLoader : public AssetLoader<Texture> {
public:
  explicit RenderTargetLoader(
    const Rc<Texture> &asset, const u32 width, const u32 height, const bool includeDepth = true,
    const u32 samples = 0
  )
      : AssetLoader{asset}, mWidth{width}, mHeight{height}, mIncludeDepth{includeDepth}, mSamples{samples} {}

protected:
  bool loadInBackground() override;

  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: No fallback method for textures (yet), just log the error
    DNH_LOG_ERROR("Failed to load texture [{}]", name());
  }

private:
  u32 mWidth;
  u32 mHeight;
  bool mIncludeDepth;
  u32 mSamples;
};

//****************************************************************************
// TextureManager
//****************************************************************************
class TextureManager final : public AssetManager<Texture> {
  friend class AssetRegistry;

  explicit TextureManager(tf::Executor &executor);

  static constexpr auto MAX_RESERVED_RENDERTARGET = 3;

  Rc<AssetInfoPanel<Texture>> mInfoPanel;

  static const String TARGET_TRANSITION;

  static Vec<AssetColumn<Texture>> infoColumns();

public:
  // Public so Box<TextureManager> (std::unique_ptr, AssetRegistry.hpp) can destroy it via
  // the default deleter - friend class AssetRegistry above only grants AssetRegistry's own
  // code access, not std::default_delete<TextureManager>'s. The constructor stays private:
  // that is the invariant that actually matters (only AssetRegistry may create one).
  ~TextureManager() override = default;

  static TextureManager &instance();

  Rc<Texture> texture(const String &name) const { return find(name); }

  // --- Creation Methods ---
  Rc<Texture> createFromFile(const String &path, bool genMipmap);
  // Starts decoding the file on a worker thread and returns at once with a texture still in the Loading state (nullptr if the file
  // is missing; the same texture if it is already on its way). The GPU upload happens on the main thread, a little each frame, in
  // update(); a createFromFile() of the same path meanwhile waits for it.
  Rc<Texture> createFromFileAsync(const String &path, bool genMipmap);
  Rc<Texture>
  createRenderTarget(const String &name, u32 width = 0U, u32 height = 0U, bool includeDepth = true, u32 samples = 0U);
  Rc<Texture> createFromPixels(const String &name, u32 width, u32 height, Vec<u8> pixels);

  // Not cached under a shared name: the caller owns the only reference. Use for one-shot
  // or high-cardinality surfaces (e.g. dynamic glyph atlases, see text/GlyphAtlas.cpp) that
  // would otherwise grow the name->asset cache without bound, one dead entry per call.
  Rc<Texture> createAnonymousFromPixels(String debugName, u32 width, u32 height, Vec<u8> pixels);
  Rc<Texture> createAnonymousEmpty(String debugName, u32 width, u32 height);

  // Loads an encoded image (PNG/JPG/...) from an arbitrary in-memory stream instead of a
  // FileManager-resolved path - used for embedded textures pulled out of a model file by
  // Mesh::Loader (graphics/Mesh.cpp).
  Rc<Texture> createFromStream(const String &name, const Rc<Stream> &stream, bool genMipmap);

  // From a picture decoded beforehand (decodeImage), on a worker thread for instance
  Rc<Texture> createFromImage(const String &name, DecodedImage image, bool genMipmap);

  // The same two, but uploaded by update() as those of createFromFileAsync() are
  Rc<Texture> createFromStreamAsync(const String &name, const Rc<Stream> &stream, bool genMipmap);
  Rc<Texture> createFromImageAsync(const String &name, DecodedImage image, bool genMipmap);

  Rc<AssetInfoPanel<Texture>> infoPanel() const { return mInfoPanel; }

  static String reservedRenderTargetName(int index);

  // Builds the primary/secondary/reserved render targets sized to engine().graphics()'s
  // current render size and registers the primary/secondary ones with Graphics. Called
  // once by AssetRegistry::initialize() (from Graphics::initialize(), once the render size is
  // set) after this manager's own construction (which only creates TARGET_TRANSITION - see the ctor).
  void initializeBackBuffers();
};
} // namespace danmakufu
