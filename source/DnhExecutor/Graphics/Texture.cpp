#include "Texture.hpp"
#include "Core/Path.hpp"
#include "Graphics.hpp"

#include <SDL3_image/SDL_image.h>

using namespace danmakufu;
using GLTexture = globjects::Texture;
using Framebuffer = globjects::Framebuffer;
using Renderbuffer = globjects::Renderbuffer;

static constexpr size_t getBitsPerPixel(const GLenum internalFormat) {
  switch (internalFormat) {
  case GL_RGBA8:
    return 4;
  case GL_RGB8:
    return 3;
  case GL_RG16F:
    return 4;
  case GL_RGBA16F:
    return 8;
  default:
    return 4;
  }
}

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

  return totalPixels * getBitsPerPixel(mInternalFormat);
}

//****************************************************************************
// Texture
//****************************************************************************
bool Texture::Loader::loadInBackground(const Rc<Stream> &stream) {
  const Box<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
    IMG_Load_IO(stream->baseStream(), false),
    SDL_DestroySurface,
  };
  if (!surface) {
    DNH_LOG_ERROR("SDL_image could not load {}: {}", name(), SDL_GetError());
    return false;
  }

  const Box<SDL_Surface, decltype(&SDL_DestroySurface)> optimizedSurface{
    SDL_ConvertSurface(surface.get(), SDL_PIXELFORMAT_RGBA32),
    SDL_DestroySurface,
  };
  if (!optimizedSurface) {
    DNH_LOG_ERROR("SDL_ConvertSurface failed for {}: {}", name(), SDL_GetError());
    return false;
  }

  asset().mWidth = static_cast<u32>(optimizedSurface->w);
  asset().mHeight = static_cast<u32>(optimizedSurface->h);
  asset().mMipLevels = mGenerateMipmap ? static_cast<u32>(std::bit_width(std::max(asset().mWidth, asset().mHeight)))
                                       : 1;

  mRawData.resize(optimizedSurface->h * optimizedSurface->pitch);
  ranges::copy_n(static_cast<byte *>(optimizedSurface->pixels), mRawData.size(), mRawData.begin());

  return true;
}

bool Texture::Loader::finalizeOnMainThread() {
  // OpenGL Upload
  auto texture = std::make_unique<GLTexture>(GL_TEXTURE_2D);

  // Standard parameters
  texture->setParameter(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  texture->setParameter(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  const GLenum minFilter = mGenerateMipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
  texture->setParameter(GL_TEXTURE_MIN_FILTER, minFilter);
  texture->setParameter(GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  // Upload the pixels
  // Note: SDL_PIXELFORMAT_RGBA32 maps to GL_RGBA and GL_UNSIGNED_BYTE
  texture->image2D(0, GL_RGBA8, asset().mWidth, asset().mHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, mRawData.data());

  // Handle Mipmaps
  if (mGenerateMipmap) {
    texture->generateMipmap();
  }

  asset().mTexture = std::move(texture);

  return true;
}

bool Texture::RenderTargetLoader::loadInBackground(const Rc<Stream> &) { return true; }

bool Texture::RenderTargetLoader::finalizeOnMainThread() {
  asset().mType = TextureType::RENDER_TARGET;
  asset().mWidth = mWidth;
  asset().mHeight = mHeight;

  asset().mFbo = std::make_unique<Framebuffer>();

  // 1. Create Color Attachment (Texture)
  asset().mTexture = std::make_unique<GLTexture>(GL_TEXTURE_2D);
  asset().mTexture->image2D(0, GL_RGBA8, mWidth, mHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  asset().mFbo->attachTexture(GL_COLOR_ATTACHMENT0, asset().mTexture.get(), 0);

  // 2. Create Depth Attachment (Renderbuffer)
  asset().mRbo = std::make_unique<Renderbuffer>();
  asset().mRbo->storage(GL_DEPTH24_STENCIL8, mWidth, mHeight);
  asset().mFbo->attachRenderBuffer(GL_DEPTH_STENCIL_ATTACHMENT, asset().mRbo.get());

  if (asset().mFbo->checkStatus() != GL_FRAMEBUFFER_COMPLETE) {
    DNH_LOG_ERROR("Failed to create render target [{}]: Framebuffer is incomplete", asset().name());
    return false;
  }

  return true;
}

//****************************************************************************
// TextureManager
//****************************************************************************
const String TextureManager::TARGET_TRANSITION = "__RENDERTARGET_TRANSITION__";

TextureManager::TextureManager() { createRenderTarget(TARGET_TRANSITION); }

Rc<Texture> TextureManager::texture(const String &name) {
  Lock lock(mMutex);
  return fetchCache(name);
}

Rc<Texture> TextureManager::createFromFile(const String &path, const bool genMipmap) {
  Lock lock(mMutex);

  if (const auto tex = texture(path)) {
    assert(tex->type() == TextureType::TEXTURE); // Should not already exist as a render target
    return tex;
  }

  return loadFromFile<Texture::Loader>(path, genMipmap);
}

Rc<Texture> TextureManager::createFromFileAsync(const String &path, const bool genMipmap) {
  Lock lock(mMutex);

  if (const auto tex = texture(path)) {
    assert(tex->type() == TextureType::TEXTURE); // Should not already exist as a render target
    return tex;
  }

  return loadFromFileAsync<Texture::Loader>(path, genMipmap);
}

Rc<Texture> TextureManager::createRenderTarget(const String &name, const u32 width, const u32 height) {
  Lock lock(mMutex);

  if (const auto tex = texture(name)) {
    assert(tex->type() == TextureType::RENDER_TARGET);        // Should not already exist as a texture
    assert(tex->width() == width && tex->height() == height); // Should have the same dimensions if it already exists
    return tex;
  }

  return load<Texture::RenderTargetLoader>(name, nullptr, width, height);
}

//****************************************************************************
// TextureInfoPanel
//****************************************************************************
TextureInfoPanel::TextureInfoPanel() : mVideoMemory(0) {}

void TextureInfoPanel::update() {
  TextureManager &manager = TextureManager::instance();
  {
    Lock lock(Logger::GetTop()->GetLock());

    mDisplayList.clear();
    for (auto &data : manager.mTextures | views::values) {
      mDisplayList.push_back(TextureDisplay(data));
    }

    // Sort new data as well
    if (TextureDisplay::imguiSortSpecs) {
      if (mDisplayList.size() > 1) {
        ranges::sort(mDisplayList, TextureDisplay::compare);
      }
    }
  }
}

void TextureInfoPanel::processGui() {
  if (const float ht = ImGui::GetContentRegionAvail().y - 32;
      ImGui::BeginChild("ptexture_child_table", ImVec2(0, ht), 0, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable |
                                      ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg |
                                      ImGuiTableFlags_Sortable /*| ImGuiTableFlags_SortMulti*/;

    if (ImGui::BeginTable("ptexture_table", 7, flags)) {
      ImGui::TableSetupScrollFreeze(0, 1);

      constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort, sortNone = ImGuiTableColumnFlags_NoSort;
      constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
      ImGui::TableSetupColumn("Address", sortDef, 0, +TextureDisplay::Column::Address);
      ImGui::TableSetupColumn("Name", colFlags | sortDef, 160, +TextureDisplay::Column::Name);
      ImGui::TableSetupColumn("Path", colFlags | sortDef, 200, +TextureDisplay::Column::FullPath);
      ImGui::TableSetupColumn("Uses", sortDef, 0, +TextureDisplay::Column::Uses);
      ImGui::TableSetupColumn("Width", sortNone, 0, +TextureDisplay::Column::_NoSort);
      ImGui::TableSetupColumn("Height", sortNone, 0, +TextureDisplay::Column::_NoSort);
      ImGui::TableSetupColumn("Size", colFlags | sortDef, 100, +TextureDisplay::Column::Size);

      ImGui::TableHeadersRow();

      if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsDirty) {
          TextureDisplay::imguiSortSpecs = specs;
          if (mDisplayList.size() > 1) {
            ranges::sort(mDisplayList, TextureDisplay::compare);
          }
          // TextureDisplay::imguiSortSpecs = nullptr;

          specs->SpecsDirty = false;
        }
      }

      {
        ImGui::PushFont(nullptr, 15);

#define SETCOL(_i, _s)                                                                                                 \
  ImGui::TableSetColumnIndex(_i);                                                                                      \
  ImGui::Text((_s).c_str());

        ImGuiListClipper clipper;
        clipper.Begin(mDisplayList.size());
        while (clipper.Step()) {
          for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const TextureDisplay &item = mDisplayList[i];

            ImGui::TableNextRow();

            SETCOL(0, item.strAddress);

            SETCOL(1, item.fileName);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fileName.c_str());

            SETCOL(2, item.fullPath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fullPath.c_str());

            SETCOL(3, std::to_string(item.countRef));
            SETCOL(4, std::to_string(item.wd));
            SETCOL(5, std::to_string(item.ht));
            SETCOL(6, std::to_string(item.size));
          }
        }

        ImGui::PopFont();
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Indent(6);
}

// --------------------------------------------------------------------------------------------

const ImGuiTableSortSpecs *TextureInfoPanel::TextureDisplay::imguiSortSpecs = nullptr;

TextureInfoPanel::TextureDisplay::TextureDisplay(const Rc<Texture> &data)
    : address(reinterpret_cast<uintptr_t>(data.get())), strAddress(std::format("{}", address)) {

  fileName = path_t{data->name()}.filename().string();
  fullPath = data->name();

  countRef = data.use_count();

  wd = data->width();
  ht = data->height();
  size = data->resourceSize();

  dataRef = data;
  textureType = data->type();
}

bool TextureInfoPanel::TextureDisplay::compare(const TextureDisplay &a, const TextureDisplay &b) {
  for (const auto specs = Span{imguiSortSpecs->Specs, static_cast<size_t>(imguiSortSpecs->SpecsCount)};
       const auto &spec : specs) {
    std::strong_ordering rcmp = std::strong_ordering::equal;

    switch (static_cast<Column>(spec.ColumnUserID)) {
    case Column::Address:
      rcmp = a.address <=> b.address;
      break;
    case Column::Uses:
      rcmp = a.countRef <=> b.countRef;
      break;
    case Column::Size:
      rcmp = a.size <=> b.size;
      break;

    case Column::Name:
      rcmp = a.fileName <=> b.fileName;
      break;
    case Column::FullPath:
      rcmp = a.fullPath <=> b.fullPath;
      break;

    default:
      break;
    }

    if (rcmp != 0) {
      if (spec.SortDirection == ImGuiSortDirection_Ascending) {
        return rcmp < 0;
      }
      return rcmp > 0;
    }
  }

  // Final fallback
  return a.address < b.address;
}
