#include "Texture.hpp"
#include "Graphics.hpp"

#include <SDL3_image/SDL_image.h>

using namespace danmakufu;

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

//****************************************************************************
// Texture
//****************************************************************************
bool Texture::Loader::loadInBackground() {
  SDL::GPUCommandBuffer commandBuffer = mGPUDevice.AcquireCommandBuffer();
  SDL::GPUCopyPass copyPass = commandBuffer.BeginCopyPass();

  int width, height;
  asset().mTexture = IMG_LoadGPUTexture_IO(mGPUDevice, copyPass, mStream->baseStream(), false, &width, &height);

  if (!asset().mTexture) {
    DNH_LOG_ERROR("Failed to load GPU texture {} from stream: {}", name(), SDL::GetError());
    return false;
  }

  asset().mWidth = static_cast<u32>(width);
  asset().mHeight = static_cast<u32>(height);
  asset().mMipLevels = mGenerateMipmap ? static_cast<u32>(std::bit_width(std::max(asset().mWidth, asset().mHeight)))
                                       : 1;

  copyPass.End();

  if (mGenerateMipmap && asset().mMipLevels > 1) {
    commandBuffer.GenerateMipmapsForTexture(asset().mTexture);
  }

  commandBuffer.Submit();

  return true;
}

bool Texture::Loader::finalizeOnMainThread() { return true; }

bool Texture::RenderTargetLoader::loadInBackground() { return true; }

bool Texture::RenderTargetLoader::finalizeOnMainThread() {
  asset().mType = TextureType::RENDER_TARGET;
  asset().mWidth = mWidth;
  asset().mHeight = mHeight;

  // 1. Create Color Texture (Texture)
  asset().mTexture = mGPUDevice.CreateTexture({
    .type = SDL::GPU_TEXTURETYPE_2D,
    .format = SDL::GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    .usage = SDL::GPU_TEXTUREUSAGE_COLOR_TARGET | SDL::GPU_TEXTUREUSAGE_SAMPLER,
    .width = mWidth,
    .height = mHeight,
    .layer_count_or_depth = 1,
    .num_levels = 1,
    .sample_count = SDL::GPU_SAMPLECOUNT_1,
  });
  if (!asset().mTexture) {
    DNH_LOG_ERROR("Failed to create color target texture for [{}]", asset().name());
    return false;
  }

  // 2. Create Depth Texture (Renderbuffer)
  asset().mDepthTexture = mGPUDevice.CreateTexture({
    .type = SDL::GPU_TEXTURETYPE_2D,
    .format = SDL::GPU_TEXTUREFORMAT_D16_UNORM,
    .usage = SDL::GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
    .width = mWidth,
    .height = mHeight,
    .layer_count_or_depth = 1,
    .num_levels = 1,
    .sample_count = SDL::GPU_SAMPLECOUNT_1,
  });

  if (!asset().mDepthTexture) {
    DNH_LOG_ERROR("Failed to create depth target texture for [{}]", asset().name());
    return false;
  }

  return true;
}

//****************************************************************************
// TextureManager
//****************************************************************************
const String TextureManager::TARGET_TRANSITION = "__RENDERTARGET_TRANSITION__";

TextureManager::TextureManager() { createRenderTarget(TARGET_TRANSITION); }

Rc<Texture> TextureManager::texture(const String &name) { return fetchCache(name); }

Rc<Texture> TextureManager::createFromFile(const String &path, const bool genMipmap) {
  Lock lock(this->lock());

  if (const auto tex = texture(path)) {
    assert(tex->type() == TextureType::TEXTURE); // Should not already exist as a render target
    return tex;
  }

  return loadFromFile<Texture::Loader>(path, genMipmap, mGPUDevice);
}

Rc<Texture> TextureManager::createFromFileAsync(const String &path, const bool genMipmap) {
  Lock lock(this->lock());

  if (const auto tex = texture(path)) {
    assert(tex->type() == TextureType::TEXTURE); // Should not already exist as a render target
    return tex;
  }

  return loadFromFileAsync<Texture::Loader>(path, genMipmap, mGPUDevice);
}

Rc<Texture> TextureManager::createRenderTarget(const String &name, const u32 width, const u32 height) {
  Lock lock(this->lock());

  if (const auto tex = texture(name)) {
    assert(tex->type() == TextureType::RENDER_TARGET);        // Should not already exist as a texture
    assert(tex->width() == width && tex->height() == height); // Should have the same dimensions if it already exists
    return tex;
  }

  return load<Texture::RenderTargetLoader>(name, width, height, mGPUDevice);
}

//****************************************************************************
// TextureManager::InfoPanel
//****************************************************************************
TextureManager::InfoPanel::InfoPanel() : LogPanel{"Texture"} {}

void TextureManager::InfoPanel::update() {
  mDisplayList.clear();

  {
    Lock lock(mManager.lock());
    mDisplayList.assign_range(mManager.validAssets() |
                              views::transform([](const Rc<Texture> &tex) { return TextureDisplay{tex}; }));
  }

  // Sort new data as well
  if (TextureDisplay::imguiSortSpecs) {
    if (mDisplayList.size() > 1) {
      ranges::sort(mDisplayList, TextureDisplay::compare);
    }
  }
}

void TextureManager::InfoPanel::processGui() {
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
  ImGui::TextUnformatted((_s).c_str());

        ImGuiListClipper clipper;
        clipper.Begin(mDisplayList.size());
        while (clipper.Step()) {
          for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const TextureDisplay &item = mDisplayList[i];

            ImGui::TableNextRow();

            SETCOL(0, item.strAddress);

            SETCOL(1, item.fileName);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", item.fileName.c_str());

            SETCOL(2, item.fullPath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", item.fullPath.c_str());

            SETCOL(3, std::to_string(item.usageCount));
            SETCOL(4, std::to_string(item.width));
            SETCOL(5, std::to_string(item.height));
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

const ImGuiTableSortSpecs *TextureManager::InfoPanel::TextureDisplay::imguiSortSpecs = nullptr;

TextureManager::InfoPanel::TextureDisplay::TextureDisplay(const Rc<Texture> &data)
    : address(data.get()), strAddress(std::format("{}", address)) {

  fileName = Path::fileName(data->name());
  fullPath = data->name();

  usageCount = data.use_count() - 1;

  width = data->width();
  height = data->height();
  size = data->resourceSize();

  textureType = data->type();
}

bool TextureManager::InfoPanel::TextureDisplay::compare(const TextureDisplay &a, const TextureDisplay &b) {
  for (const auto specs = Span{imguiSortSpecs->Specs, static_cast<size_t>(imguiSortSpecs->SpecsCount)};
       const auto &spec : specs) {
    std::strong_ordering rcmp = std::strong_ordering::equal;

    switch (static_cast<Column>(spec.ColumnUserID)) {
    case Column::Address:
      rcmp = a.address <=> b.address;
      break;
    case Column::Uses:
      rcmp = a.usageCount <=> b.usageCount;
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
