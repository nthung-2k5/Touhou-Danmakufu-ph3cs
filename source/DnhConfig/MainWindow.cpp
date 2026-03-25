#include "MainWindow.hpp"
#include "Constant.hpp"
#include "Input/Input.hpp"
#include "Util/Math.hpp"
#include "Util/Path.hpp"

#include <glbinding/gl/gl.h>

#include <Version.hpp>

#include <imgui_internal.h>
#include <imgui_stdlib.h>

using namespace danmakufu;
using namespace gl;

static const String CONFIG_VERSION_STR = String(WINDOW_TITLE) + " " DNH_VERSION;

//*******************************************************************
// MainWindow
//*******************************************************************
MainWindow::MainWindow()
    : DnhImGuiWindow{{.title = CONFIG_VERSION_STR,
                      .width = 560,
                      .height = 600,
                      .minWidth = 16 * 2 + 136 * 3,
                      .minHeight = 320,
                      .maxWidth = None,
                      .maxHeight = None,
                      .resizable = true}} {
  setImGuiStyle(1);
  moveWindowCenter();

  int w{};
  SDL_GetWindowMinimumSize(mWindow.get(), &w, nullptr);
  SDL_SetWindowMinimumSize(mWindow.get(), w + ImGui::GetStyle().ItemSpacing.x * 2 + 4, 320);

  for (auto size : {8, 14, 16, 20, 24}) {
    const String key = std::format("Arial{}", size);
    addUserFont(ImGuiAddFont(key, "Arial", size));
  }

  for (auto size : {18, 20}) {
    const String key = std::format("Arial{}_Ex", size);
    addUserFont(ImGuiAddFont(key, "Arial", size,
                             {
                                 {0x0020, 0x00FF}, // ASCII
                                 {0x2190, 0x2199}, // Arrows
                             }));
  }

  DnhImGuiWindow::resetFont();
  initializePanels();

  DnhConfiguration::instance().loadConfigFile();
  DnhConfiguration::instance().loadDefinitionFile();

  loadConfig();
}

bool MainWindow::loop() {
  for (const auto &panel : mPanelList) {
    panel->loop();
  }

  return DnhImGuiWindow::loop();
}

bool MainWindow::onEvent(SDL_Event &event) { return DnhImGuiWindow::onEvent(event); }

void MainWindow::initializePanels() {
  mPanelList.push_back(std::make_unique<DevicePanel>(*this));
  mPanelList.push_back(std::make_unique<KeyPanel>(*this));

  {
    auto panelOption = std::make_unique<OptionPanel>(*this);
    mOptionPanel = panelOption.get();
    mPanelList.push_back(MOVE(panelOption));
  }

  for (const auto &panel : mPanelList) {
    panel->initialize();
  }

  mCurrentPanel = nullptr;
}

void MainWindow::loadConfig() const {
  for (const auto &panel : mPanelList) {
    panel->loadConfiguration();
  }
}

void MainWindow::saveConfig() const {
  for (const auto &panel : mPanelList) {
    panel->saveConfiguration();
  }

  auto &config = DnhConfiguration::instance();
  config.saveConfigFile();
}

void MainWindow::clearConfig() const {
  for (const auto &panel : mPanelList) {
    panel->defaultSettings();
    panel->saveConfiguration();
  }

  auto &config = DnhConfiguration::instance();
  config.saveConfigFile();
}

void MainWindow::setImGuiStyle(const float scale) {
  ImGuiStyle style;
  ImGui::StyleColorsLight(&style);

  style.ChildBorderSize = style.FrameBorderSize = style.PopupBorderSize = style.TabBorderSize = style.WindowBorderSize =
      1.0f;
  style.ChildRounding = style.FrameRounding = style.GrabRounding = style.PopupRounding = style.ScrollbarRounding =
      style.TabRounding = style.WindowRounding = 0.0f;

  constexpr ImVec4 lightBlue(0.62f, 0.80f, 1.00f, 1.00f);
  constexpr ImVec4 darkBlue(0.06f, 0.53f, 0.98f, 1.00f);

  style.Colors[ImGuiCol_Button] = ImVec4(0.73f, 0.73f, 0.73f, 0.40f);
  style.Colors[ImGuiCol_ButtonHovered] = lightBlue;
  style.Colors[ImGuiCol_ButtonActive] = darkBlue;

  style.Colors[ImGuiCol_TabActive] = ImVec4(0.70f, 0.70f, 1.00f, 1.00f);
  style.Colors[ImGuiCol_TabHovered] = lightBlue;

  style.Colors[ImGuiCol_ScrollbarGrabHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgActive] = darkBlue;
  // style.Colors[] = ;

  DnhImGuiWindow::setImGuiStyle(style);
}

void MainWindow::processGui() {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();

  constexpr ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  ImGui::PushFont(mFontMap["Arial16"]);

  if (ImGui::Begin("MainWindow", nullptr, flags)) {
    if (ImGui::BeginMainMenuBar()) {
      if (ImGui::BeginMenu("Menu")) {
        if (ImGui::MenuItem("Save and Exit")) {
          saveConfig();
          quit();
        }
        if (ImGui::MenuItem("Exit without Saving", "Alt+F4")) {
          quit();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Start Game")) {
          if (startGame()) {
            quit();
          }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Restore tab default")) {
          if (mCurrentPanel) mCurrentPanel->defaultSettings();
        }
        if (ImGui::MenuItem("Restore all defaults")) {
          for (const auto &panel : mPanelList) {
            panel->defaultSettings();
          }
        }
        ImGui::EndMenu();
      }
      ImGui::EndMainMenuBar();
    }

    // ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (const float ht = ImGui::GetContentRegionAvail().y - 32;
        ImGui::BeginChild("ChildW_Tabs", ImVec2(0, ht), false, 0)) {
      if (ImGui::BeginTabBar("TabBar_Tabs", ImGuiTabBarFlags_NoCloseWithMiddleMouseButton)) {
        for (auto &panel : mPanelList) {
          if (ImGui::BeginTabItem(panel->getTabName().c_str())) {
            mCurrentPanel = panel.get();
            panel->processGui();

            ImGui::EndTabItem();
          }
        }

        ImGui::EndTabBar();
      }
    }
    ImGui::EndChild();

    {
      constexpr ImVec2 buttonSize(136, 28);
      if (ImGui::Button("Save and Exit", buttonSize)) {
        saveConfig();
        quit();
      }
      ImGui::SameLine();
      if (ImGui::Button("Exit without Saving", ImVec2(0, 28))) {
        quit();
      }
      ImGui::SameLine();
      if (ImGui::Button("Start Game", buttonSize)) {
        if (startGame()) {
          quit();
        }
      }
    }

    ImGui::End();
  }

  ImGui::PopFont();
}

bool MainWindow::startGame() const {
  const String exePath = mOptionPanel->getExecutablePath();

  if (!exePath.empty()) {
    const SDL_PropertiesID props = SDL_CreateProperties();

    Array<const char *, 2> args = {exePath.c_str(), nullptr};
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args.data());
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);

    SDL_Process *process = SDL_CreateProcessWithProperties(props);

    if (process) {
      // Since it's a background process, we don't need to track it.
      // Destroying the handle DOES NOT kill the process; it just cleans up
      // the SDL-side metadata.
      SDL_DestroyProcess(process);
    } else {
      SDL_Log("Failed to launch: %s", SDL_GetError());
    }

    SDL_DestroyProperties(props);
    /*
    if (res == 0) {
            String log = StringUtility::Format("Could not start the game. [%s]\r\n",
    ErrorUtility::GetLastErrorMessage().c_str()); Logger::WriteError(log); return;
    }
    */
    return process;
  }

  return false;
}

//*******************************************************************
// DevicePanel
//*******************************************************************
DevicePanel::DevicePanel(MainWindow &window) : Panel{"Display", window} {}

bool DevicePanel::initialize() {
  int samples = 0;
  glGetIntegerv(GL_MAX_SAMPLES, &samples);

  mMSAAList.clear();
  mMSAAList.emplace_back(0, "None (Default)");

  if (samples > 1) {
    mMSAAList.append_range(
        views::iota(1) | views::transform([](const int n) { return 1 << n; }) |
        views::take_while([=](const int val) { return val <= samples; }) |
        views::transform([](const int s) { return MultisampleInfo{s, std::format("MSAA {}x", s)}; }));
  }

  defaultSettings();

  return true;
}

void DevicePanel::defaultSettings() {
  mConfig.screenMode = ScreenMode::SCREENMODE_WINDOW;

  mConfig.fpsType = RefreshRate::FPS_NORMAL;
  mConfig.colorMode = ColorMode::COLOR_MODE_32BIT;

  mConfig.useVSync = true;
  mConfig.borderlessFullscreen = true;

  mConfig.windowSizeIndex = 0;
  mSelectedMSAA = 0; // No multisampling
}

void DevicePanel::loadConfiguration() {
  mSelectedMSAA = 0;
  for (int i = 0; i < mMSAAList.size(); ++i) {
    if (mMSAAList[i].msaa == mConfig.multiSamples) {
      mSelectedMSAA = i;
      break;
    }
  }
}

void DevicePanel::saveConfiguration() {
  mConfig.multiSamples = 0;
  if (mSelectedMSAA < mMSAAList.size()) mConfig.multiSamples = mMSAAList.at(mSelectedMSAA).msaa;
}

static ImVector<ImRect> s_GroupLabelStack;
#define ImGuiBeginGroupPanel(_name, _size) ImGuiExt::BeginGroupPanel(&s_GroupLabelStack, _name, _size);
#define ImGuiEndGroupPanel() ImGuiExt::EndGroupPanel(&s_GroupLabelStack);

void DevicePanel::processGui() {
  const float wd = ImGui::GetContentRegionAvail().x;

  {
    ImGuiBeginGroupPanel("Display", ImVec2(wd - 2, 0.0f));
    ImGui::Dummy(ImVec2(0, 2));

    {
      auto windowSizeToString = [&](const int idx) -> String {
        if (idx >= mConfig.windowSizeList.size()) return "";
        const Magnum::Vector2i &pt = mConfig.windowSizeList.at(idx);
        return std::format("{}x{}", pt.x(), pt.y());
      };

      ImGui::PushItemWidth(300 - ImGui::GetCursorPosX());

      if (ImGui::BeginCombo("Window Size", windowSizeToString(mConfig.windowSizeIndex).c_str(), 0)) {
        for (int i = 0; i < mConfig.windowSizeList.size(); ++i) {
          const bool selected = mConfig.windowSizeIndex == i;
          if (ImGui::Selectable(windowSizeToString(i).c_str(), selected)) mConfig.windowSizeIndex = i;

          if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }

      ImGui::PopItemWidth();
    }

    ImGui::Dummy(ImVec2(0, 2));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 2));

    {
      ImGuiExt::EnumRadioButton("Fullscreen", &mConfig.screenMode, ScreenMode::SCREENMODE_FULLSCREEN);
      ImGui::SameLine();
      ImGuiExt::EnumRadioButton("Windowed", &mConfig.screenMode, ScreenMode::SCREENMODE_WINDOW);
    }

    ImGui::NewLine();

    ImGui::Checkbox("Use Borderless Windowed in Fullscreen Mode", &mConfig.borderlessFullscreen);
    ImGui::Checkbox("Enable VSync in Exclusive Fullscreen", &mConfig.useVSync);

    ImGui::Dummy(ImVec2(0, 1));
    ImGuiEndGroupPanel();
  }

  ImGui::NewLine();

  {
    ImGuiBeginGroupPanel("Graphics", ImVec2(wd - 2, 0.0f));
    ImGui::Dummy(ImVec2(0, 1));

    const float wd2 = ImGui::GetContentRegionAvail().x - 2;

    {
      ImGuiBeginGroupPanel("Anti-Aliasing", ImVec2(wd2, 0.0f));
      ImGui::Dummy(ImVec2(0, 1));

      ImGui::PushItemWidth(300 - ImGui::GetCursorPosX());

      if (constexpr ImGuiComboFlags comboFlags = 0;
          ImGui::BeginCombo("##antialiaslist", mMSAAList.at(mSelectedMSAA).name.c_str(), comboFlags)) {
        for (int i = 0; i < mMSAAList.size(); ++i) {
          const bool selected = i == mSelectedMSAA;
          if (ImGui::Selectable(mMSAAList.at(i).name.c_str(), selected)) mSelectedMSAA = i;

          if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
      }

      ImGui::PopItemWidth();

      ImGui::Dummy(ImVec2(0, 2));
      ImGuiEndGroupPanel();
    }

    // ImGui::NewLine();

    {
      ImGuiBeginGroupPanel("Color Mode", ImVec2(wd2, 0.0f));

      ImGuiExt::EnumRadioButton("32-bit (Recommended)", &mConfig.colorMode, ColorMode::COLOR_MODE_32BIT);
      ImGui::SameLine();
      ImGuiExt::EnumRadioButton("16-bit", &mConfig.colorMode, ColorMode::COLOR_MODE_16BIT);

      ImGuiEndGroupPanel();
    }

    // ImGui::NewLine();

    {
      ImGuiBeginGroupPanel("Frameskip", ImVec2(wd2, 0.0f));

      ImGuiExt::EnumRadioButton("None (Recommended)", &mConfig.fpsType, RefreshRate::FPS_NORMAL);
      ImGui::SameLine();
      ImGuiExt::EnumRadioButton("1/2", &mConfig.fpsType, RefreshRate::FPS_HALF);
      ImGui::SameLine();
      ImGuiExt::EnumRadioButton("1/3", &mConfig.fpsType, RefreshRate::FPS_THIRD);
      ImGui::SameLine();
      ImGuiExt::EnumRadioButton("Automatic", &mConfig.fpsType, RefreshRate::FPS_VARIABLE);

      ImGuiEndGroupPanel();
    }

    ImGui::Dummy(ImVec2(0, 2));
    ImGuiEndGroupPanel();
  }
}

//*******************************************************************
// KeyPanel
//*******************************************************************
KeyPanel::KeyPanel(MainWindow &window) : Panel{"Input", window} {}

bool KeyPanel::initialize() {
  mActionMap[VirtualKey::KEY_LEFT] = KeyBindData("Left");
  mActionMap[VirtualKey::KEY_RIGHT] = KeyBindData("Right");
  mActionMap[VirtualKey::KEY_UP] = KeyBindData("Up");
  mActionMap[VirtualKey::KEY_DOWN] = KeyBindData("Down");

  mActionMap[VirtualKey::KEY_OK] = KeyBindData("Accept");
  mActionMap[VirtualKey::KEY_CANCEL] = KeyBindData("Cancel");

  mActionMap[VirtualKey::KEY_SHOT] = KeyBindData("Shot");
  mActionMap[VirtualKey::KEY_BOMB] = KeyBindData("Bomb");
  mActionMap[VirtualKey::KEY_SLOWMOVE] = KeyBindData("Focus");
  mActionMap[VirtualKey::KEY_USER1] = KeyBindData("User 1");
  mActionMap[VirtualKey::KEY_USER2] = KeyBindData("User 2");

  mActionMap[VirtualKey::KEY_PAUSE] = KeyBindData("Pause");

  defaultSettings();

  return true;
}

void KeyPanel::defaultSettings() {
  mActionMap[VirtualKey::KEY_LEFT].setKeys(SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
  mActionMap[VirtualKey::KEY_RIGHT].setKeys(SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
  mActionMap[VirtualKey::KEY_UP].setKeys(SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP);
  mActionMap[VirtualKey::KEY_DOWN].setKeys(SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN);

  mActionMap[VirtualKey::KEY_OK].setKeys(SDL_SCANCODE_Z, SDL_GAMEPAD_BUTTON_SOUTH);
  mActionMap[VirtualKey::KEY_CANCEL].setKeys(SDL_SCANCODE_X, SDL_GAMEPAD_BUTTON_EAST);

  mActionMap[VirtualKey::KEY_SHOT].setKeys(SDL_SCANCODE_Z, SDL_GAMEPAD_BUTTON_SOUTH);
  mActionMap[VirtualKey::KEY_BOMB].setKeys(SDL_SCANCODE_X, SDL_GAMEPAD_BUTTON_EAST);
  mActionMap[VirtualKey::KEY_SLOWMOVE].setKeys(SDL_SCANCODE_LSHIFT, SDL_GAMEPAD_BUTTON_WEST);
  mActionMap[VirtualKey::KEY_USER1].setKeys(SDL_SCANCODE_C, SDL_GAMEPAD_BUTTON_NORTH);
  mActionMap[VirtualKey::KEY_USER2].setKeys(SDL_SCANCODE_V, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);

  mActionMap[VirtualKey::KEY_PAUSE].setKeys(SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);

  mConfig.gamepadResponse = 500;
  setGamepadResponse();
}

void KeyPanel::loadConfiguration() {
  auto &config = DnhConfiguration::instance();

  for (const auto &action : mActionMap | views::keys) {
    if (const auto vk = config.getVirtualKey(action)) {
      mActionMap[action].setKeys(vk->scancode, 0, vk->gamepadButton);
    }
  }

  setGamepadResponse();
}

void KeyPanel::saveConfiguration() {
  auto &config = DnhConfiguration::instance();

  for (auto &[action, bind] : mActionMap) {
    if (const auto vk = config.getVirtualKey(action)) {
      vk->scancode = bind.keyboardButton;
      vk->gamepadIndex = bind.gamepadDevice;
      vk->gamepadButton = bind.gamepadButton;
    }
  }
}

void KeyPanel::setGamepadResponse() const {
  auto &input = Input::instance();
  for (size_t gamepadIndex = 0; gamepadIndex < input.getGamepadDeviceCount(); ++gamepadIndex) {
    input.getGamepadDevice(static_cast<int16_t>(gamepadIndex))->responseThreshold = mConfig.gamepadResponse;
  }
}

static stdch::milliseconds getCurrentMs() {
  const auto sysNow = stdch::system_clock::now();
  return stdch::duration_cast<stdch::milliseconds>(sysNow.time_since_epoch());
};

void KeyPanel::processGui() {
  const auto &input = Input::instance();
  const float wd = ImGui::GetContentRegionAvail().x;

  {
    ImGuiBeginGroupPanel("Gamepad Devices", ImVec2(wd - 2, 0));
    ImGui::Dummy(ImVec2(0, 2));

    {

      auto getGamepadName = [&](const int16_t idx) -> String {
        if (idx >= input.getGamepadDeviceCount()) return "(No gamepad detected)";
        return SDL_GetGamepadName(input.getGamepadDevice(idx)->gamepad.get());
      };

      const bool gamepadAvailable = input.getGamepadDeviceCount() > 0;

      if (!gamepadAvailable) ImGui::BeginDisabled();
      {
        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x);

        if (ImGui::BeginCombo("##paddevicelist", getGamepadName(mSelectedGamepad).c_str(), 0)) {
          for (int16_t index = 0; index < input.getGamepadDeviceCount(); ++index) {
            const bool selected = index == mSelectedGamepad;
            if (ImGui::Selectable(getGamepadName(index).c_str(), selected)) mSelectedGamepad = index;

            if (selected) ImGui::SetItemDefaultFocus();
          }
          ImGui::EndCombo();
        }

        ImGui::PopItemWidth();
      }
      if (!gamepadAvailable) ImGui::EndDisabled();
    }

    ImGui::Dummy(ImVec2(0, 1));
    ImGuiEndGroupPanel();
  }

  ImGui::Dummy(ImVec2(0, 2));

  {
    if (ImGui::BeginTabBar("TabBar_Key_Tabs", ImGuiTabBarFlags_NoCloseWithMiddleMouseButton)) {
      // Do not move this, _RescanDevices may happen mid-way between this function (??)
      const bool gamepadAvailable = input.getGamepadDeviceCount() > 0;

      const Input::GamepadInputDevice *selectedDevice = input.getGamepadDevice(static_cast<int16_t>(mSelectedGamepad));

      if (ImGui::BeginTabItem("Key Config", nullptr, 0)) {
        if (const ImVec2 rgn = ImGui::GetContentRegionAvail();
            ImGui::BeginChild("ChildW_Key_Test_Buttons", ImVec2(rgn.x, rgn.y), false, 0)) {
          struct TmpPopupData1 {
            bool isInit = true;
            bool open = false;
            bool isKeyboard;

            VirtualKey action;
            KeyBindData *keyBindData;

            bool awaitingInput;
            stdch::milliseconds startTime;
            int16_t pressedKey;
          };

          static TmpPopupData1 popupData1;

          //------------------------------------------------------------------------

          const char *name = selectedDevice ? SDL_GetGamepadName(selectedDevice->gamepad.get()) : nullptr;
          ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(16, 16, 192, 255));
          ImGui::Text("Controller button layout: %s", !gamepadAvailable ? "(No gamepad detected)"
                                                      : name            ? name
                                                                        : "(Unknown controller model)");
          ImGui::PopStyleColor();

          ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 2.0f);
          ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
          ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(6, 4));
          ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, IM_COL32(224, 224, 255, 255));
          ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, IM_COL32(8, 8, 8, 255));
          ImGui::PushStyleColor(ImGuiCol_TableBorderLight, IM_COL32(128, 128, 128, 255));

          ImGui::PushFont(mMainWindow.getFontMap()["Arial18_Ex"]);

          constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersOuter |
                                                 ImGuiTableFlags_BordersV | ImGuiTableFlags_BordersInnerH;
          if (ImGui::BeginTable("Table_ActionKeys", 3, tableFlags)) {
            ImGui::TableSetupColumn(
                "Action",
                ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_NoResize | ImGuiTableColumnFlags_WidthFixed, 96);
            ImGui::TableSetupColumn("Keyboard", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Gamepad", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();

            for (auto &[action, keyBindData] : mActionMap) {
              const String &actionName = keyBindData.name;

              ImGui::TableNextRow();

              ImGui::TableSetColumnIndex(0);
              ImGui::Dummy(ImVec2(0, 1));
              ImGui::Text(actionName.c_str());

              ImVec2 buttonSize(-1, 28);
              auto calculateColor = [this](const int64_t timeDiff) {
                const ImVec4 &orgColor = mMainWindow.defaultStyleColors.at(ImGuiCol_Button);
                const float rate = std::clamp<float>(timeDiff / static_cast<float>(KeyBindData::FADE_DURATION), 0, 1);
                return IM_COL32(Math::Lerp::Smooth<int>(64, orgColor.x * 255, rate),
                                Math::Lerp::Smooth<int>(128, orgColor.y * 255, rate),
                                Math::Lerp::Smooth<int>(255, orgColor.z * 255, rate),
                                Math::Lerp::Smooth<int>(255, orgColor.w * 255, rate));
              };

              ImGui::TableSetColumnIndex(1);
              {
                const int64_t timerDiff = (getCurrentMs() - keyBindData.fadeTimer[0]).count();
                const bool showColor = timerDiff < KeyBindData::FADE_DURATION;
                if (showColor) {
                  const ImU32 color = calculateColor(timerDiff);
                  ImGui::PushStyleColor(ImGuiCol_Button, color);
                  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
                }

                const char *bindKeyboardStr = SDL_GetScancodeName(keyBindData.keyboardButton);
                String btnText = std::format("{}##{:02d}", bindKeyboardStr, static_cast<int>(action));
                // String btnText = StringUtility::Format("{}##{}", cTimer, action);
                if (ImGui::Button(btnText.c_str(), buttonSize)) {
                  popupData1.isInit = true;
                  popupData1.open = true;
                  popupData1.isKeyboard = true;
                  popupData1.action = action;
                  popupData1.keyBindData = &keyBindData;
                }

                if (showColor) ImGui::PopStyleColor(2);
                // if (bDuplicate)
                //	ImGui::PopStyleColor();
              }

              ImGui::TableSetColumnIndex(2);
              if (!gamepadAvailable) ImGui::BeginDisabled();
              {
                const SDL_GamepadButton bindPad = keyBindData.gamepadButton;

                String padButtonName = SDL_GetGamepadStringForButton(bindPad);

                if (padButtonName.empty()) padButtonName = std::format("Button{:02d}", static_cast<int16_t>(bindPad));

                const int64_t timerDiff = (getCurrentMs() - keyBindData.fadeTimer[1]).count();
                const bool showColor = timerDiff < KeyBindData::FADE_DURATION;
                if (showColor) {
                  const ImU32 color = calculateColor(timerDiff);
                  ImGui::PushStyleColor(ImGuiCol_Button, color);
                  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
                }

                String btnText = std::format("{}##pad{:02d}", padButtonName, static_cast<int>(action));
                if (ImGui::Button(btnText.c_str(), buttonSize)) {
                  popupData1.isInit = true;
                  popupData1.open = true;
                  popupData1.isKeyboard = false;
                  popupData1.action = action;
                  popupData1.keyBindData = &keyBindData;
                }

                if (showColor) {
                  ImGui::PopStyleColor(2);
                }
              }
              if (!gamepadAvailable) ImGui::EndDisabled();
            }

            // ImGui::Dummy(ImVec2(0, 0.5f));
            ImGui::EndTable();
          }

          ImGui::PopFont();

          ImGui::PopStyleColor(3);
          ImGui::PopStyleVar(3);

          // Another workaround, popups don't work properly inside tables or something
          {
            if (popupData1.open) {
              const String popupTitle = std::format("Key remap: {}", popupData1.keyBindData->name);
              ImGui::OpenPopup(popupTitle.c_str());

              if (popupData1.isInit) {
                popupData1.awaitingInput = true;
                popupData1.startTime = stdch::milliseconds(0);
                popupData1.pressedKey = -1;

                popupData1.isInit = false;
              }

              ImGui::PushFont(mMainWindow.getFontMap()["Arial20_Ex"]);

              const ImGuiViewport *viewport = ImGui::GetMainViewport();

              const float popupSizeX = viewport->WorkSize.x * 0.75f;
              // float popupSizeY = 150;
              float popupSizeY = 104;

              const ImVec2 center = viewport->GetCenter();
              ImGui::SetNextWindowSize(ImVec2(popupSizeX, popupSizeY), ImGuiCond_Appearing);
              ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

              if (ImGui::BeginPopupModal(popupTitle.c_str(), nullptr,
                                         ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
                auto closeButton = [&popupSizeY](const float buttonSize) {
                  const float wd = ImGui::GetContentRegionAvail().x;
                  const float size = buttonSize + ImGui::GetStyle().FramePadding.x * 2;

                  ImGui::SetCursorPosY(popupSizeY - 38);
                  ImGui::Separator();

                  ImGui::SetCursorPosX((wd - size) / 2);

                  // ImGui::SetItemDefaultFocus();
                  if (ImGui::Button("Cancel", ImVec2(buttonSize, 0))) throw 0; // Jump to popup close
                };

                KeyBindData *keyBindData = popupData1.keyBindData;

                try {
                  if (popupData1.awaitingInput) {
                    ImGui::Text("Press any key (%s)...", popupData1.isKeyboard ? "Keyboard" : "Controller");

                    closeButton(80);

                    if (popupData1.isKeyboard) {
                      for (const SDL_Scancode keyId : views::iota(0, SDL_SCANCODE_COUNT) | views::transform([](int i) {
                                                        return static_cast<SDL_Scancode>(i);
                                                      })) {
                        if (const KeyState state = input.getKeyState(keyId); state == KeyState::KEY_PUSH) {
                          popupData1.pressedKey = keyId;
                          break;
                        }
                      }
                    } else {
                      for (int16_t button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; button++) {
                        if (const KeyState state = input.getGamepadState(0, static_cast<SDL_GamepadButton>(button));
                            state == KeyState::KEY_PUSH) {
                          popupData1.pressedKey = button;
                          break;
                        }
                      }
                    }

                    if (popupData1.pressedKey >= 0) {
                      popupData1.startTime = getCurrentMs();
                      popupData1.awaitingInput = false;
                    }
                  }
                  /*
                  else {
                          auto nowMs = GetCurrentMs();
                          auto timeSinceRemap = (nowMs - popupData1.startTime).count();

                          if (timeSinceRemap <= 2000) {		// 2s timer
                                  if (timeSinceRemap > 200) {		// 0.2s delay
                                          // Jump to popup close on any key press
                                          for (int16_t iMouse = 0; iMouse < DirectInput::MAX_MOUSE_BUTTON; ++iMouse) {
                                                  if (input.GetMouseState(iMouse) == KEY_PUSH)
                                                          throw 0;
                                          }
                                          for (int16_t iKey = 0; iKey < DirectInput::MAX_KEY; ++iKey) {
                                                  if (input.GetKeyState(iKey) == KEY_PUSH)
                                                          throw 0;
                                          }
                                          for (int16_t iPad = 0; iPad < listPadDeviceKeyMap_.size(); ++iPad) {
                                                  for (int16_t iButton = 0; iButton < DirectInput::MAX_PAD_STATE;
                  ++iButton) { if (input.GetPadState(iPad, iButton) == KEY_PUSH) throw 0;
                                                  }
                                          }
                                  }

                                  String keyAsStr;
                                  if (popupData1.bKeyboard) {
                                          keyAsStr = listKeyCode_.GetCodeText(popupData1.pressedKey);
                                  }
                                  else {
                                          keyAsStr = ControllerMap::GetNameFromButton(
                                                  pControllerKeyMap, popupData1.pressedKey);
                                  }

                                  ImGui::Text("Remapped \"%s\" to %s",
                                          pKeybindData->name.c_str(), keyAsStr.c_str());
                                  ImGui::NewLine();
                                  ImGui::Text("Press any key to close.");

                                  _CloseButton(80);
                          }
                          else {
                                  throw 0;
                          }
                  }
                  */
                  else {
                    throw 0;
                  }
                } catch (int close) {
                  if (close == 0) {
                    ImGui::CloseCurrentPopup();

                    if (popupData1.pressedKey >= 0) {
                      if (popupData1.isKeyboard) {
                        keyBindData->keyboardButton = static_cast<SDL_Scancode>(popupData1.pressedKey);
                        keyBindData->fadeTimer[0] = getCurrentMs();
                      } else {
                        keyBindData->gamepadDevice = 0;
                        keyBindData->gamepadButton = static_cast<SDL_GamepadButton>(popupData1.pressedKey);
                        keyBindData->fadeTimer[1] = getCurrentMs();
                      }
                    }

                    popupData1.open = false;
                  }
                }

                ImGui::EndPopup();
              }

              ImGui::PopFont();
            }
          }
        }

        ImGui::EndChild();
        ImGui::EndTabItem();
      }

      if (ImGui::BeginTabItem("Input Devices")) {
        if (const ImVec2 rgn = ImGui::GetContentRegionAvail();
            ImGui::BeginChild("ChildW_Key_InputDevices", ImVec2(rgn.x, rgn.y), false, 0)) {
          auto displayDevice = [&](const char *title, const Option<const char *> productString,
                                   const Option<SDL_GUID> &productGuid, const uint32_t instanceID,
                                   const uint16_t vendorID, const uint16_t productID) {
            ImGui::Text(title);
            ImGui::Indent(32);

            auto addText = [](const char *text1, const String &text2, const float offset = 150) {
              ImGui::Text(text1);
              ImGui::SameLine(offset);
              ImGui::Text(text2.c_str());
            };

            if (productString) addText("Product name:", *productString);

            if (productGuid) {
              static Array<char, 128> guidBuffer;
              SDL_GUIDToString(*productGuid, guidBuffer.data(), sizeof(guidBuffer));
              addText("Product GUID:", guidBuffer.data());
            }
            if (instanceID) addText("Instance ID:", std::format("0x{:08X}", instanceID));

            if (vendorID) {
              ImGui::Text("Vendor ID:");
              ImGui::SameLine(32 + 80);
              ImGui::Text(std::format("0x{:04x}", vendorID).c_str());
            }

            if (productID) {
              ImGui::SameLine(200);
              ImGui::Text("Product ID:");
              ImGui::SameLine(200 + 80);
              ImGui::Text(std::format("0x{:04x}", productID).c_str());
            }

            ImGui::Unindent(32);
          };

          auto &keyboards = input.getKeyboardDevice()->keyboardList;
          for (int i = 0; i < keyboards.size(); ++i) {
            String title = std::format("Keyboard {}", i);
            const auto &[id, name] = keyboards.at(i);
            displayDevice(title.c_str(), name, None, id, 0, 0);
          }

          auto &mice = input.getMouseDevice()->mouseList;
          for (int i = 0; i < mice.size(); ++i) {
            String title = std::format("Mouse {}", i);
            const auto &[id, name] = mice.at(i);
            displayDevice(title.c_str(), name, None, id, 0, 0);
          }

          // TODO: Gamepad details
          for (int i = 0; i < input.getGamepadDeviceCount(); ++i) {
            String title = std::format("Controller {}", i);
            const auto device = input.getGamepadDevice(i);
            displayDevice(title.c_str(), device->name, device->productGuid, device->id, device->vendorID,
                          device->productID);
          }
        }

        ImGui::EndChild();
        ImGui::EndTabItem();
      }

      // TODO: Implement gamepad calibration UI, but uh... shmup + joystick = ???
      // if (!gamepadAvailable) ImGui::BeginDisabled();
      // if (ImGui::BeginTabItem("Controller Calibration")) {
      //   if (ImGui::BeginChild("ChildW_Key_ControllerCalibrate",
      //                         ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y), false, 0))
      //                         {
      //     ImGui::Dummy(ImVec2(0, 2));
      //
      //     ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 2.0f);
      //     ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
      //
      //     const Input::GamepadInputDevice *gamepad = input.GetPadDevice(mSelectedGamepad);
      //
      //     {
      //       // ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(188, 220, 255, 255));
      //       ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
      //       ImGui::PushStyleColor(ImGuiCol_SliderGrab, IM_COL32(178, 178, 255, 255));
      //       ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, IM_COL32(60, 60, 255, 255));
      //
      //       ImGui::Text("Analog stick response threshold (Default: 500)");
      //       ImGui::PushItemWidth(320);
      //       ImGui::SliderInt("##pad_response_slider", &mConfig.gamepadResponse, 100, 900);
      //       ImGui::PopItemWidth();
      //
      //       setGamepadResponse();
      //
      //       ImGui::PopStyleColor(3);
      //     }
      //
      //     ImGuiWindowFlags window_flags = ImGuiWindowFlags_None | ImGuiWindowFlags_NoScrollWithMouse;
      //
      //     // Render XY analog
      //     {
      //       if (ImGui::BeginChild("ChildW_Key_Test_Axes_XY", ImVec2(142, 145), true, window_flags)) {
      //         ImGui::Text(" X/Y Analog Stick");
      //
      //         ImDrawList *drawList = ImGui::GetWindowDrawList();
      //
      //         auto canvasSize = ImVec2(112, 100);
      //
      //         ImVec2 canvasLT = ImGui::GetCursorScreenPos();
      //         canvasLT.x += 6;
      //         canvasLT.y += 2;
      //
      //         auto canvasRB = ImVec2(canvasLT.x + canvasSize.x, canvasLT.y + canvasSize.y);
      //         auto canvasCenter = ImVec2(canvasLT.x + canvasSize.x / 2, canvasLT.y + canvasSize.y / 2);
      //
      //         auto crossRange = ImVec2(canvasSize.x - 20, canvasSize.y - 20);
      //
      //         float padResponseRate = mConfig.gamepadResponse / 1000.0f * 0.5f;
      //         auto canvasLT_2 = ImVec2(canvasCenter.x - crossRange.x * padResponseRate,
      //                                  canvasCenter.y - crossRange.y * padResponseRate);
      //         auto canvasRB_2 = ImVec2(canvasCenter.x + crossRange.x * padResponseRate,
      //                                  canvasCenter.y + crossRange.y * padResponseRate);
      //
      //         drawList->AddRectFilled(canvasLT, canvasRB, IM_COL32(200, 200, 224, 255));
      //         drawList->AddRectFilled(canvasLT_2, canvasRB_2, IM_COL32(230, 230, 255, 255));
      //         drawList->AddRect(canvasLT, canvasRB, IM_COL32(24, 24, 48, 255));
      //
      //         float crossX = canvasCenter.x + padState->lX * crossRange.x / 1000.0f * 0.5f;
      //         float crossY = canvasCenter.y + padState->lY * crossRange.y / 1000.0f * 0.5f;
      //
      //         constexpr float LINE_SPAN = 6.0f;
      //
      //         drawList->PushClipRect(canvasLT, canvasRB, true);
      //         drawList->AddLine(ImVec2(crossX - LINE_SPAN, crossY), ImVec2(crossX + LINE_SPAN, crossY),
      //                           IM_COL32(0, 0, 0, 255), 1.2f);
      //         drawList->AddLine(ImVec2(crossX, crossY - LINE_SPAN), ImVec2(crossX, crossY + LINE_SPAN),
      //                           IM_COL32(0, 0, 0, 255), 1.2f);
      //         drawList->PopClipRect();
      //       }
      //       ImGui::EndChild();
      //     }
      //
      //     ImGui::SameLine();
      //
      //     // Render other axes
      //     {
      //       if (float wd2 = ImGui::GetContentRegionAvail().x - 4;
      //           ImGui::BeginChild("ChildW_Key_Test_Axes_Other", ImVec2(wd2, 145), true, window_flags)) {
      //         ImGui::PushStyleColor(ImGuiCol_PlotHistogram, IM_COL32(32, 144, 255, 255));
      //
      //         auto renderAxisDisplay = [&](int index, const int value, const char *text) {
      //           float progress = 50 + static_cast<float>(value) / 1000 * 50;
      //
      //           ImGui::ItemSize(ImVec2(48, 0));
      //           ImGui::Text(text);
      //           ImGui::SameLine(86);
      //
      //           ImGui::ProgressBar(0.5f + static_cast<float>(value) / 1000 * 0.5f, ImVec2(128, 15), "");
      //           ImGui::SameLine();
      //
      //           ImGui::Text("%d", value);
      //         };
      //
      //         constexpr int INDENT = 4;
      //
      //         ImGui::Dummy(ImVec2(0, 10));
      //         ImGui::Indent(INDENT);
      //         renderAxisDisplay(0, padState->lZ, "Z Axis");
      //         renderAxisDisplay(1, padState->lRx, "X Rotation");
      //         renderAxisDisplay(2, padState->lRy, "Y Rotation");
      //         renderAxisDisplay(3, padState->lRz, "Z Rotation");
      //         ImGui::Unindent(INDENT);
      //
      //         ImGui::PopStyleColor();
      //       }
      //       ImGui::EndChild();
      //     }
      //
      //     // Render POV Hat
      //     {
      //       if (ImGui::BeginChild("ChildW_Key_Test_POVHat", ImVec2(142, 164), true, window_flags)) {
      //         ImGui::Text(" POV Hat #0");
      //
      //         ImDrawList *drawList = ImGui::GetWindowDrawList();
      //
      //         float wd2 = ImGui::GetContentRegionAvail().x;
      //         float circleRadius = 50;
      //
      //         ImVec2 canvasLT = ImGui::GetCursorScreenPos();
      //         // canvasLT.x += 6;
      //         canvasLT.y -= 2;
      //
      //         auto canvasCenter = ImVec2(canvasLT.x + wd2 / 2, canvasLT.y + wd2 / 2);
      //
      //         drawList->AddCircle(canvasCenter, circleRadius, IM_COL32(24, 24, 48, 255));
      //
      //         drawList->AddCircleFilled(canvasCenter, 8, IM_COL32(200, 200, 224, 255), 16);
      //         drawList->AddCircle(canvasCenter, 8, IM_COL32(24, 24, 48, 255), 16);
      //
      //         int povDir = static_cast<int>(padState->rgdwPOV[0]);
      //         if (povDir >= 0) {
      //           auto addTriangle = [&](double angle) {
      //             angle = Math::DegreeToRadian(angle);
      //             Vector2 sincos = {cosf(angle), sinf(angle)};
      //
      //             ImVec2 verts[3] = {
      //                 ImVec2(0, -circleRadius),
      //                 ImVec2(-12, -circleRadius + 12),
      //                 ImVec2(12, -circleRadius + 12),
      //             };
      //             for (int i = 0; i < 3; ++i) {
      //               Vector2 vert = {verts[i].x, verts[i].y};
      //               Math::Rotate2D(vert, sincos);
      //               verts[i] = ImVec2(canvasCenter.x + vert[0], canvasCenter.y + vert[1]);
      //             }
      //
      //             drawList->AddTriangleFilled(verts[0], verts[1], verts[2], IM_COL32(32, 144, 255, 255));
      //           };
      //
      //           addTriangle(povDir / 100.0f);
      //         }
      //
      //         ImGui::Dummy(ImVec2(0, 108));
      //         // ImGui::Indent(wd2 / 2 - 16);
      //         ImGui::Text(" %d", povDir);
      //       }
      //       ImGui::EndChild();
      //     }
      //
      //     ImGui::SameLine();
      //
      //     // Render buttons
      //     {
      //       if (float wd2 = ImGui::GetContentRegionAvail().x - 4;
      //           ImGui::BeginChild("ChildW_Key_Test_Buttons", ImVec2(wd2, 164), true, window_flags)) {
      //         ImGui::Text(" Buttons");
      //
      //         ImVec2 canvasLT = ImGui::GetCursorScreenPos();
      //
      //         ImGui::Dummy(ImVec2(0, 12));
      //         ImGui::Indent(8);
      //
      //         ImGui::PushFont(mMainWindow.getFontMap()["Arial14"]);
      //
      //         float cursorXOrg = ImGui::GetCursorPosX();
      //         float cursorX = cursorXOrg;
      //
      //         auto addButton = [&](int buttonId) {
      //           const float cursorY = ImGui::GetCursorPosY();
      //           ImGui::Text("%02d", buttonId);
      //
      //           ImDrawList *drawList = ImGui::GetWindowDrawList();
      //
      //           ImU32 colorFill1 = IM_COL32(32, 144, 255, 255);
      //           ImU32 colorFill2 = IM_COL32(32, 144, 255, 48);
      //           constexpr ImU32 colorEdge = IM_COL32(24, 24, 48, 255);
      //
      //           const auto circleCenter = ImVec2(canvasLT.x + cursorX + 20, canvasLT.y + cursorY - 21);
      //
      //           drawList->AddCircleFilled(circleCenter, 10, padState->rgbButtons[buttonId] ? colorFill1 : colorFill2,
      //                                     16);
      //           drawList->AddCircle(circleCenter, 10, colorEdge, 16);
      //         };
      //
      //         for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT;) {
      //           ImGui::SetCursorPosX(cursorX);
      //           addButton(i);
      //
      //           cursorX += 54;
      //           i++;
      //           if (i % 6 == 0) {
      //             cursorX = cursorXOrg;
      //             ImGui::Dummy(ImVec2(0, 18));
      //           } else {
      //             ImGui::SameLine();
      //           }
      //         }
      //
      //         ImGui::PopFont();
      //       }
      //
      //       ImGui::EndChild();
      //     }
      //
      //     ImGui::PopStyleVar(2);
      //   }
      //   ImGui::EndChild();
      //
      //   ImGui::EndTabItem();
      // }
      // if (!gamepadAvailable) ImGui::EndDisabled();

      ImGui::EndTabBar();
    }
  }
}

//*******************************************************************
// OptionPanel
//*******************************************************************
OptionPanel::OptionPanel(MainWindow &window) : Panel{"Option", window} {}

bool OptionPanel::initialize() {
  defaultSettings();
  return true;
}

void OptionPanel::defaultSettings() {
  mConfig.showLogWindow = false;
  mConfig.writeLogToFile = false;
  mConfig.showCursor = true;

  mExecutablePath = DNH_EXE_NAME;
}

void OptionPanel::loadConfiguration() {
  const auto &config = DnhConfiguration::instance();

  mExecutablePath = config.executableLaunchPath;
}

void OptionPanel::saveConfiguration() {
  auto &config = DnhConfiguration::instance();

  config.executableLaunchPath = !mExecutablePath.empty() ? mExecutablePath : DNH_EXE_NAME;
}

void OptionPanel::processGui() {
  const float availableWidth = ImGui::GetContentRegionAvail().x;

  {
    ImGuiBeginGroupPanel("Game Executable Path", ImVec2(availableWidth - 2, 0.0f));
    ImGui::Dummy(ImVec2(0, 2));

    const ImGuiStyle &style = ImGui::GetStyle();

    const auto buttonLabel = "Browse";
    const float buttonWidth = ImGui::CalcTextSize(buttonLabel).x + style.FramePadding.x * 2.0f;

    {
      const float inputWidth = ImGui::GetContentRegionAvail().x - buttonWidth - style.ItemSpacing.x;
      ImGui::SetNextItemWidth(inputWidth);

      ImGui::InputTextWithHint("##exepath", "Select the game executable path", &mExecutablePath,
                               ImGuiInputTextFlags_ReadOnly);
    }

    ImGui::SameLine();

    if (ImGui::Button(buttonLabel, ImVec2(buttonWidth, ImGui::GetFrameHeight()))) {
      browseExecutablePath();
    }

    ImGui::Dummy(ImVec2(0, 1));
    ImGuiEndGroupPanel();
  }

  ImGui::NewLine();

  {
    ImGuiBeginGroupPanel("Options", ImVec2(availableWidth - 2, 0.0f));
    ImGui::Dummy(ImVec2(0, 2));

    ImGui::Checkbox("Show LogWindow on startup", &mConfig.showLogWindow);
    ImGui::Checkbox("Save LogWindow logs to file", &mConfig.writeLogToFile);
    ImGui::Checkbox("Hide mouse cursor", &mConfig.showCursor);

    ImGui::Dummy(ImVec2(0, 1));
    ImGuiEndGroupPanel();
  }
}

void OptionPanel::browseExecutablePath() {
  SDL_ShowOpenFileDialog(
      [](void *userdata, const char *const *filelist, int /*filter*/) {
        OptionPanel &panel = *static_cast<OptionPanel *>(userdata);
        if (*filelist) {
          const path_t path{*filelist};

          try {
            const fs::path canonicalPath = fs::canonical(path);
            const fs::path canonicalBase = fs::canonical(Path::getModuleDirectory());

            if (fs::path relative = canonicalPath.lexically_relative(canonicalBase);
                !relative.empty() && *relative.begin() != "..") {
              panel.mExecutablePath = relative.string();
            }
          } catch (...) {
          }
        }
      },
      this, mMainWindow.mWindow.get(), nullptr, 0, nullptr, false);
}
