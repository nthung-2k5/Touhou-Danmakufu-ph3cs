#include "Shader.hpp"
#include "GLSL.hpp"

#include "Utility/ShaderParser.hpp"
#include "Utility/Utility.hpp"

#include <globjects/base/StaticStringSource.h>

using namespace danmakufu;

//*******************************************************************
// Program
//*******************************************************************

bool Program::Loader::loadInBackground() {
  String vertexSource{ShaderLibrary::UBERSHADER};
  String fragmentSource{ShaderLibrary::UBERSHADER};

  // TODO: optimize this
  Vec vertexDefines = {ShaderLibrary::VERTEX_SHADER_DEFINES};
  Vec fragmentDefines = {ShaderLibrary::FRAGMENT_SHADER_DEFINES};

  vertexDefines.reserve(5);
  fragmentDefines.reserve(5);

#define COMMON_DEFINE(x)                                                                                               \
  vertexDefines.emplace_back(ShaderLibrary::x##_DEFINES);                                                              \
  fragmentDefines.emplace_back(ShaderLibrary::x##_DEFINES);

  switch (mFormat) {
  case ShaderFormat::SHADER_2D:
    COMMON_DEFINE(RENDER_2D)
    break;
  case ShaderFormat::SHADER_3D:
    COMMON_DEFINE(RENDER_3D)
    break;
  case ShaderFormat::SHADER_2D_INSTANCING:
    COMMON_DEFINE(RENDER_2D)
    COMMON_DEFINE(INSTANCING)
    break;
  case ShaderFormat::SHADER_3D_INSTANCING:
    COMMON_DEFINE(RENDER_3D)
    COMMON_DEFINE(INSTANCING)
    break;
  case ShaderFormat::VISUAL_INTERSECTION_A:
    COMMON_DEFINE(VISUAL_INTERSECTION_A)
    break;
  case ShaderFormat::VISUAL_INTERSECTION_B:
    COMMON_DEFINE(VISUAL_INTERSECTION_B)
    break;
  default:
    DNH_LOG_ERROR("Unknown shader format for [{}]", name());
    return false;
  }
#undef COMMON_DEFINE

  if (mStream != nullptr) {
    String source(mStream->length(), '\0');

    mStream->read(memory::asWritableBytes(source));
    if (source.empty()) return false;

    auto parseResult = ShaderParser::parse(source);

    if (!parseResult) {
      DNH_LOG_ERROR("Failed to parse shader [{}]: {}", name(), parseResult.error());
      return false;
    }

    auto &[vertex, fragment] = *parseResult;

    if (!vertex.code.empty()) {
      vertexDefines.emplace_back(ShaderLibrary::USER_VERTEX_DEFINES);

      Array<Str, 2> userVertexCode = {vertex.headers, vertex.code};
      vertexSource = StringUtils::replace(vertexSource,
                                          ShaderLibrary::USER_VERTEX_PLACEHOLDER,
                                          StringUtils::join('\n', userVertexCode));
    }

    if (!fragment.code.empty()) {
      fragmentDefines.emplace_back(ShaderLibrary::USER_FRAGMENT_DEFINES);

      Array<Str, 2> userFragmentCode = {fragment.headers, fragment.code};
      fragmentSource = StringUtils::replace(fragmentSource,
                                            ShaderLibrary::USER_VERTEX_PLACEHOLDER,
                                            StringUtils::join('\n', userFragmentCode));
    }
  }

  vertexSource = StringUtils::replace(vertexSource,
                                      ShaderLibrary::DEFINES_PLACEHOLDER,
                                      StringUtils::join('\n', vertexDefines));

  fragmentSource = StringUtils::replace(fragmentSource,
                                        ShaderLibrary::DEFINES_PLACEHOLDER,
                                        StringUtils::join('\n', fragmentDefines));

  auto vertexStringSource = globjects::Shader::sourceFromString(vertexSource);
  auto fragmentStringSource = globjects::Shader::sourceFromString(fragmentSource);

  ManagedShader vertexShader = {std::make_unique<globjects::Shader>(GL_VERTEX_SHADER, vertexStringSource.get()),
                                MOVE(vertexStringSource)};
  ManagedShader fragmentShader = {std::make_unique<globjects::Shader>(GL_FRAGMENT_SHADER, fragmentStringSource.get()),
                                  MOVE(fragmentStringSource)};

  asset().mVertexShader = MOVE(vertexShader);
  asset().mFragmentShader = MOVE(fragmentShader);

  return true;
}

bool Program::Loader::finalizeOnMainThread() {
  if (!asset().mVertexShader.first->compile()) {
    DNH_LOG_ERROR("Failed to compile vertex shader [{}]: {}", name(), asset().mVertexShader.first->infoLog());
    return false;
  }

  if (!asset().mFragmentShader.first->compile()) {
    DNH_LOG_ERROR("Failed to compile fragment shader [{}]: {}", name(), asset().mFragmentShader.first->infoLog());
    return false;
  }

  asset().attach(asset().mVertexShader.first.get(), asset().mFragmentShader.first.get());

  return true;
}

//*******************************************************************
// ShaderManager
//*******************************************************************
ShaderManager::ShaderManager() = default;

Rc<Program> ShaderManager::program(const String &name) { return fetchCache(name); }

Rc<Program> ShaderManager::createFromFile(const String &path, const ShaderFormat format) {
  Lock lock(this->lock());

  if (const auto shader = program(path)) {
    return shader;
  }

  return loadFromFile<Program::Loader>(path, format);
}

Rc<Program> ShaderManager::createFromFileAsync(const String &path, const ShaderFormat format) {
  Lock lock(this->lock());

  if (const auto shader = program(path)) {
    return shader;
  }

  return loadFromFileAsync<Program::Loader>(path, format);
}

Rc<Program> ShaderManager::createFromText(const String &name, const String &source, const ShaderFormat format) {
  Lock lock(this->lock());

  if (const auto shader = program(name)) {
    return shader;
  }

  const auto stream = std::make_shared<MemoryStream>(memory::asBytes(source));
  return load<Program::Loader>(name, stream, format);
}

Rc<Program> ShaderManager::createFromTextAsync(const String &name, const String &source, const ShaderFormat format) {
  Lock lock(this->lock());

  if (const auto shader = program(name)) {
    return shader;
  }

  const auto stream = std::make_shared<MemoryStream>(memory::asBytes(source));
  return loadAsync<Program::Loader>(name, stream, format);
}

//****************************************************************************
// ShaderManager::InfoPanel
//****************************************************************************
ShaderManager::InfoPanel::InfoPanel() : LogPanel{"Shader"} {}

void ShaderManager::InfoPanel::update() {
  mDisplayList.clear();
  // Add built-in shaders
#define ADD_BUILTIN(_eff, _name) addData(_name, (size_t)(_eff), nullptr);

  ADD_BUILTIN(renderLib->GetRender2DShader(), ShaderSource::nameRender2D_);
  ADD_BUILTIN(renderLib->GetInstancing2DShader(), ShaderSource::nameHwInstance2D_);
  ADD_BUILTIN(renderLib->GetInstancing3DShader(), ShaderSource::nameHwInstance3D_);
  ADD_BUILTIN(renderLib->GetIntersectVisualShader1(), ShaderSource::nameIntersectVisual1_);
  ADD_BUILTIN(renderLib->GetIntersectVisualShader2(), ShaderSource::nameIntersectVisual2_);

#undef ADD_BUILTIN

  {
    Lock lock(mManager.lock());

    // Add user shaders
    mDisplayList.append_range(mManager.validAssets() |
                              views::transform([](const Rc<Program> &data) { return ShaderDisplay(data); }));
  }

  // Sort new data as well
  if (ShaderDisplay::imguiSortSpecs) {
    if (mDisplayList.size() > 1) {
      ranges::sort(mDisplayList, ShaderDisplay::compare);
    }
  }
}

void ShaderManager::InfoPanel::processGui() {
  auto &orgTextColor = ImGui::GetStyleColorVec4(ImGuiCol_Text);

  auto tooltip = [&orgTextColor](const Action<> &gui) {
    if (ImGui::BeginItemTooltip()) {
      ImGui::PushStyleColor(ImGuiCol_Text, orgTextColor);
      gui();
      ImGui::PopStyleColor();

      ImGui::EndTooltip();
    }
  };

  if (const float ht = ImGui::GetContentRegionAvail().y;
      ImGui::BeginChild("pshader_child_table", ImVec2(0, ht), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable |
                                      ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg |
                                      ImGuiTableFlags_Sortable /*| ImGuiTableFlags_SortMulti*/;

    if (ImGui::BeginTable("pshader_table", 7, flags)) {
      ImGui::TableSetupScrollFreeze(0, 1);

      constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort;
      constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
      ImGui::TableSetupColumn("Address", sortDef, 0, +ShaderDisplay::Column::Address);
      ImGui::TableSetupColumn("Name", colFlags | sortDef, 220, +ShaderDisplay::Column::Name);
      ImGui::TableSetupColumn("Uses", sortDef, 0, +ShaderDisplay::Column::Uses);

      ImGui::TableHeadersRow();

      if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsDirty) {
          ShaderDisplay::imguiSortSpecs = specs;
          if (mDisplayList.size() > 1) {
            ranges::sort(mDisplayList, ShaderDisplay::compare);
          }
          // ShaderDisplay::imguiSortSpecs = nullptr;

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
          for (size_t i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            ShaderDisplay &item = mDisplayList[i];
            const bool builtin = !item.dataRef.has_value();

            ImGui::TableNextRow();

            if (builtin) ImGui::PushStyleColor(ImGuiCol_Text, static_cast<ImVec4>(ImColor(32, 32, 192)));

            SETCOL(0, item.strAddress);

            SETCOL(1, item.name);
            if (ImGui::IsItemHovered()) tooltip([&] { ImGui::TextUnformatted(item.name.c_str()); });

            if (!builtin) {
              SETCOL(2, std::to_string(item.usageCount));
            } else {
              ImGui::TableSetColumnIndex(2);
              ImGui::Text("[internal]");
            }

            if (builtin) ImGui::PopStyleColor();
          }
        }

        ImGui::PopFont();

#undef SETCOL
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();
}

ShaderManager::InfoPanel::ShaderDisplay::ShaderDisplay(const Rc<Program> &data)
    : address{data.get()}, strAddress{std::format("{}", address)}, name{data->name()}, usageCount{data.use_count() - 1},
      dataRef{data} {}

const ImGuiTableSortSpecs *ShaderManager::InfoPanel::ShaderDisplay::imguiSortSpecs = nullptr;

bool ShaderManager::InfoPanel::ShaderDisplay::compare(const ShaderDisplay &a, const ShaderDisplay &b) {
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
    case Column::Name:
      rcmp = a.name <=> b.name;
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
