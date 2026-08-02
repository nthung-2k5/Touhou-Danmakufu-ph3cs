#pragma once

#include "Core/Types.hpp"

#include "Configuration/DnhConfiguration.hpp"
#include "Windowing/ImGuiWindow.hpp"

//*******************************************************************
// MainWindow
//*******************************************************************
class Panel;
class OptionPanel;

class MainWindow final : public danmakufu::DnhImGuiWindow {
  friend class OptionPanel;

  Vec<Box<Panel>> mPanelList;
  Panel *mCurrentPanel;
  OptionPanel *mOptionPanel;

  bool startGame() const;

  void loadConfig() const;
  void saveConfig() const;
  void clearConfig() const;

protected:
  void setImGuiStyle(float scale) override;
  void processGui() override;

public:
  MainWindow();

  bool loop() override;
  bool onEvent(const SDL::Event &event) override;

  void initializePanels();
};

//*******************************************************************
// IPanel
//*******************************************************************
class Panel {
  String mTabName;

protected:
  MainWindow &mMainWindow;
  DnhConfiguration &mConfig{DnhConfiguration::instance()};

  explicit Panel(String tabName, MainWindow &window) : mTabName(std::move(tabName)), mMainWindow{window} {}

public:
  virtual ~Panel() = default;
  virtual bool initialize() = 0;
  virtual void defaultSettings() = 0;

  virtual void loadConfiguration() = 0;
  virtual void saveConfiguration() = 0;

  virtual void loop() {}

  virtual void processGui() = 0;

  const String &getTabName() { return mTabName; }
};

//*******************************************************************
// DevicePanel
//*******************************************************************
class DevicePanel final : public Panel {
  struct MultisampleInfo {
    int msaa;
    String name;
  };

  Vec<MultisampleInfo> mMSAAList;
  int mSelectedMSAA{};
  String rendererName;

  SDL::GPUDeviceRef mGPUDevice;

public:
  explicit DevicePanel(MainWindow &window, const SDL::GPUDevice &gpuDevice);

  bool initialize() override;
  void defaultSettings() override;

  void loadConfiguration() override;
  void saveConfiguration() override;

  void processGui() override;
};

//*******************************************************************
// KeyPanel
//*******************************************************************
class KeyPanel final : public Panel {
  class KeyListView;

  struct KeyBindData {
    static constexpr int FADE_DURATION = 1000;

    String name; // Action name

    SDL_Scancode keyboardButton; // Bound keyboard button

    int16_t gamepadDevice;           // Bound pad object
    SDL_GamepadButton gamepadButton; // Bound pad button

    stdch::milliseconds fadeTimer[2]; // Fade timer

    KeyBindData() : KeyBindData("", SDL_SCANCODE_UNKNOWN, 0, SDL_GAMEPAD_BUTTON_INVALID) {}

    explicit KeyBindData(const String &name) : KeyBindData(name, SDL_SCANCODE_UNKNOWN, 0, SDL_GAMEPAD_BUTTON_INVALID) {}

    KeyBindData(const String &name, const SDL_Scancode keyboardButton, const SDL_GamepadButton padButton)
        : KeyBindData(name, keyboardButton, 0, padButton) {}

    KeyBindData(String name, const SDL_Scancode keyboardButton, const int16_t padDevice,
                const SDL_GamepadButton padButton)
        : name(MOVE(name)) {
      setKeys(keyboardButton, padDevice, padButton);
      fadeTimer[0] = fadeTimer[1] = stdch::milliseconds::zero();
    }

    void setKeys(const SDL_Scancode button, const SDL_GamepadButton padButton) { setKeys(button, 0, padButton); }

    void setKeys(const SDL_Scancode button, const int16_t gDevice, const SDL_GamepadButton gButton) {
      keyboardButton = button;
      gamepadDevice = gDevice;
      gamepadButton = gButton;
    }
  };

  BTreeMap<VirtualKey, KeyBindData> mActionMap;

  int mSelectedGamepad{};

  void setGamepadResponse() const;

public:
  explicit KeyPanel(MainWindow &window);

  bool initialize() override;
  void defaultSettings() override;

  void loadConfiguration() override;
  void saveConfiguration() override;

  void processGui() override;
};

//*******************************************************************
// OptionPanel
//*******************************************************************
class OptionPanel final : public Panel {
  String mExecutablePath;

  void browseExecutablePath();

public:
  explicit OptionPanel(MainWindow &window);

  bool initialize() override;
  void defaultSettings() override;

  void loadConfiguration() override;
  void saveConfiguration() override;

  void processGui() override;

  String getExecutablePath() { return mExecutablePath; }
};