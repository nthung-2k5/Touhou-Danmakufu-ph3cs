#pragma once

#include "Assets/AssetManager.hpp"
#include "File/FileManager.hpp"
#include "Graphics.hpp"
#include "Utility/ImGuiLogWindow.hpp"

#include <globjects/Framebuffer.h>
#include <globjects/Renderbuffer.h>
#include <globjects/Texture.h>

namespace danmakufu {
class TextureData;
class TextureInfoPanel;

enum class TextureType : u8 { TEXTURE, RENDER_TARGET };

//****************************************************************************
// Texture
//****************************************************************************
class Texture final : public Asset {
public:
  class Loader;
  class RenderTargetLoader;

  explicit Texture(const String &name) : Asset{name} {}

  ~Texture() override = default;

  // --- Logic ---
  [[nodiscard]] globjects::Texture *texture() const {
    return readyOrElse<globjects::Texture *>(mTexture.get(), nullptr);
  }

  [[nodiscard]] globjects::Framebuffer *framebuffer() const {
    return readyOrElse<globjects::Framebuffer *>(mFbo.get(), nullptr);
  }

  [[nodiscard]] globjects::Renderbuffer *renderbuffer() const {
    return readyOrElse<globjects::Renderbuffer *>(mRbo.get(), nullptr);
  }

  [[nodiscard]] uvec2 size() const { return readyOrElse(uvec2{mWidth, mHeight}, {}); }

  [[nodiscard]] u32 width() const { return readyOrElse(mWidth, 0U); }

  [[nodiscard]] u32 height() const { return readyOrElse(mHeight, 0U); }

  [[nodiscard]] TextureType type() const { return mType; }

  [[nodiscard]] usize resourceSize() const;

private:
  TextureType mType{TextureType::TEXTURE};

  // OpenGL Resources
  Box<globjects::Texture> mTexture{nullptr};

  Box<globjects::Framebuffer> mFbo{nullptr};  // Only for Render Targets
  Box<globjects::Renderbuffer> mRbo{nullptr}; // Depth/Stencil buffer

  u32 mWidth = 0;
  u32 mHeight = 0;
  GLenum mInternalFormat = GL_RGBA8;
  GLenum mPixelFormat = GL_RGBA;
  u32 mMipLevels = 1;
};

class Texture::Loader : public AssetLoader<Texture> {
public:
  explicit Loader(const Rc<Texture> &asset, const bool generateMipmap)
      : AssetLoader{asset}, mGenerateMipmap{generateMipmap} {}

private:
  Vec<byte> mRawData; // Only used during loading, released after finalization
  bool mGenerateMipmap;

protected:
  bool loadInBackground(const Rc<Stream> &stream) override;

  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: No fallback method for textures (yet), just log the error
    DNH_LOG_ERROR("Failed to load texture [{}]", name());
  }
};

class Texture::RenderTargetLoader : public AssetLoader<Texture> {
public:
  explicit RenderTargetLoader(const Rc<Texture> &asset, const u32 width, const u32 height)
      : AssetLoader{asset}, mWidth{width}, mHeight{height} {}

protected:
  bool loadInBackground(const Rc<Stream> &) override;

  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: No fallback method for textures (yet), just log the error
    DNH_LOG_ERROR("Failed to load texture [{}]", name());
  }

private:
  u32 mWidth;
  u32 mHeight;
};

//****************************************************************************
// TextureManager
//****************************************************************************
class TextureManager final : public AssetManager<Texture>, public Singleton<TextureManager> {
  friend class Singleton;
  friend TextureInfoPanel;

  TextureManager();
  ~TextureManager() override = default;

public:
  static const String TARGET_TRANSITION;

protected:
  Mutex mMutex;

  Rc<TextureInfoPanel> mInfoPanel;

public:
  Mutex &lock() { return mMutex; }

  Rc<Texture> texture(const String &name);
  void release(const String &name);

  // --- Creation Methods ---
  Rc<Texture> createFromFile(const String &path, bool genMipmap);
  Rc<Texture> createFromFileAsync(const String &path, bool genMipmap);
  Rc<Texture> createRenderTarget(const String &name, u32 width = 0U, u32 height = 0U);

  void infoPanel(const Rc<TextureInfoPanel> &panel) { mInfoPanel = panel; }
};

//****************************************************************************
// TextureInfoPanel
//****************************************************************************
class TextureInfoPanel : public LogPanel {
  struct TextureDisplay {
    enum class Column : u8 {
      Address,
      Name,
      FullPath,
      Uses,
      Size,
      _NoSort,
    };

    uintptr_t address;
    String strAddress;
    String fileName;
    String fullPath;
    int countRef;
    u32 wd;
    u32 ht;
    u32 size;

    Weak<Texture> dataRef;
    TextureType textureType;

    explicit TextureDisplay(const Rc<Texture> &data);

    static const ImGuiTableSortSpecs *imguiSortSpecs;
    static bool IMGUI_CDECL compare(const TextureDisplay &a, const TextureDisplay &b);
  };

protected:
  Vec<TextureDisplay> mDisplayList;

public:
  TextureInfoPanel();

  void update() override;
  void processGui() override;
};
} // namespace danmakufu