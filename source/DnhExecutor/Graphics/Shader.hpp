#pragma once

#include "Graphics.hpp"
#include "Texture.hpp"

#include <globjects/Program.h>
#include <globjects/Shader.h>
#include <globjects/base/AbstractStringSource.h>

namespace danmakufu {
enum class ShaderFormat : uint8_t {
  SHADER_2D,
  SHADER_3D,
  SHADER_2D_INSTANCING,
  SHADER_3D_INSTANCING,
  VISUAL_INTERSECTION_A,
  VISUAL_INTERSECTION_B,
};

//*******************************************************************
// Program
//*******************************************************************
class Program final : public globjects::Program, public Asset {
public:
  explicit Program(const String &name) : Asset{name} {}

private:
  using ManagedShader = Pair<Box<globjects::Shader>, Box<globjects::AbstractStringSource>>;

  ManagedShader mVertexShader;
  ManagedShader mFragmentShader;

public:
  class Loader;
  using Asset::name;
};

class Program::Loader final : public AssetLoader<Program> {
  const ShaderFormat mFormat;

protected:
  bool loadInBackground(const Rc<Stream> &stream) override;
  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: Handle fallback
  }

public:
  Loader(const Rc<Program> &asset, const ShaderFormat format) : AssetLoader{asset}, mFormat{format} {}

  ~Loader() noexcept override = default;
};

//*******************************************************************
// ShaderManager
//*******************************************************************
class ShaderManager final : public AssetManager<Program>, public Singleton<ShaderManager> {
  friend class Singleton;

  ShaderManager();
  ~ShaderManager() override = default;

public:
  class InfoPanel;

  Mutex &lock() { return mMutex; }

  Rc<Program> program(const String &name);

  Rc<Program> createFromFile(const String &path, ShaderFormat format);
  Rc<Program> createFromFileAsync(const String &path, ShaderFormat format);

  Rc<Program> createFromText(const String &name, const String &source, ShaderFormat format);
  Rc<Program> createFromTextAsync(const String &name, const String &source, ShaderFormat format);

  Rc<InfoPanel> infoPanel() const { return mInfoPanel; }

private:
  Mutex mMutex;
  Rc<InfoPanel> mInfoPanel;
};

//****************************************************************************
// ShaderManager::InfoPanel
//****************************************************************************
class ShaderManager::InfoPanel final : public LogPanel {
  class ShaderDisplay {
  public:
    enum class Column : u8 {
      Address,
      Name,
      Uses,
      _NoSort,
    };

    void *address;
    String strAddress;
    String name;
    int countRef;

    Option<Weak<Program>> dataRef;

    ShaderDisplay(const String &name, void *dataAddress, Rc<Program> ref);

    static const ImGuiTableSortSpecs *imguiSortSpecs;
    static bool IMGUI_CDECL compare(const ShaderDisplay &a, const ShaderDisplay &b);
  };

  Vec<ShaderDisplay> mDisplayList;
  ShaderManager &mManager{instance()};

public:
  InfoPanel();

  void update() override;
  void processGui() override;
};
} // namespace danmakufu