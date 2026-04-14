#include "Configuration/DnhConfiguration.hpp"
#include "DnhCommon.hpp"
#include "DnhGcLibImpl.hpp"

#include "../DnhExecutor/GcLibImpl.hpp"

//*******************************************************************
// EPathProperty
//*******************************************************************
const String &EPathProperty::GetSystemResourceDirectory() {
  static String path = GetModuleDirectory() + "resource/";
  return path;
}

const String &EPathProperty::GetSystemImageDirectory() {
  static String path = GetSystemResourceDirectory() + "img/";
  return path;
}

const String &EPathProperty::GetSystemBgmDirectory() {
  static String path = GetSystemResourceDirectory() + "bgm/";
  return path;
}

const String &EPathProperty::GetSystemSeDirectory() {
  static String path = GetSystemResourceDirectory() + "se/";
  return path;
}

const String &EPathProperty::GetStgScriptRootDirectory() {
  static String path = GetModuleDirectory() + "script/";
  return path;
}

const String &EPathProperty::GetStgDefaultScriptDirectory() {
  static String path = GetStgScriptRootDirectory() + "default_system/";
  return path;
}

const String &EPathProperty::GetPlayerScriptRootDirectory() {
  static String path = GetModuleDirectory() + "script/player/";
  return path;
}

String EPathProperty::GetReplaySaveDirectory(const String &scriptPath) {
  String scriptName = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String dir = PathProperty::GetFileDirectory(scriptPath) + "replay/";
  return dir;
}

String EPathProperty::GetCommonDataPath(const String &scriptPath, const String &area) {
  String dirSave = PathProperty::GetFileDirectory(scriptPath) + "data/";
  String nameMain = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String path = dirSave + nameMain + StringUtility::Format("_common_%s.dat", area.c_str());
  return path;
}

//*******************************************************************
// ELogger
//*******************************************************************
ELogger::ELogger() {}

ELogger::~ELogger() { Close(); }

bool ELogger::Initialize() { return Initialize(false, true); }

bool ELogger::Initialize(bool bFile, bool bWindow) {
  Logger::SetTop(this);

  bWindow_ = bWindow;

  {
    Box<gstd::WindowLogger> logger(new gstd::WindowLogger());
    logger->Initialize("Window", bWindow);
    this->AddLogger(MOVE(logger));
  }
  if (bFile) {
    Box<gstd::FileLogger> logger(new gstd::FileLogger());
    logger->Initialize("File", bFile);
    this->AddLogger(MOVE(logger));
  }

  time_ = SystemUtility::GetCpuTime2();

  threadWindow_.reset(new WindowThread(this));
  threadWindow_->Start();

  return true;
}

void ELogger::LoadState() {
  for (auto &logger : listLogger_)
    logger->LoadState();
}

void ELogger::SaveState() {
  for (auto &logger : listLogger_)
    logger->SaveState();
}

void ELogger::Close() {
  _Close();
  if (threadWindow_) {
    threadWindow_->Stop();
    threadWindow_->Join(1000);
  }
}

void ELogger::_Run() {
  // Must initialize in a different thread so the window message queue doesn't cross with that of the main window's

  Logger::Initialize(bWindow_);

  while (bRun_) {
    if (listLogger_.size() > 0) {
      uint64_t currentTime = SystemUtility::GetCpuTime2();
      uint64_t timeDelta = currentTime - time_;

      for (PanelData &iPanel : listPanel_) {
        if (iPanel.updateFreq == UINT_MAX) continue;

        bool bUpdate = false;

        // Update in any of these situations:
        //    - Panel is visible, but wasn't last time
        //    - If panel is visible, update according to its update frequency value

        bool bNowVisible = iPanel.panel->IsActive();

        if (bNowVisible) {
          // Panel wasn't visible last time
          bUpdate = !iPanel.bPrevVisible;

          // Check update frequency
          if (!bUpdate) {
            iPanel.timer += timeDelta;
            bUpdate = iPanel.timer >= iPanel.updateFreq;
          }

          if (bUpdate) {
            iPanel.panel->Update();
            iPanel.timer = 0;
          }
        }

        iPanel.bPrevVisible = bNowVisible;
      }

      time_ = currentTime;
    }

    if (!Loop()) {
      break;
    }
  }

  Close();
}

bool ELogger::_AddPanel(shared_ptr<ILoggerPanel> panel, const String &name) {
  for (auto &logger : listLogger_) {
    if (auto wLogger = dynamic_cast<gstd::WindowLogger *>(logger.get())) {
      if (!wLogger->AddPanel(panel, StringUtility::ConvertWideToMulti(name))) return false;
    }
  }
  return true;
}

bool ELogger::EAddPanel(shared_ptr<ILoggerPanel> panel, const String &name, uint32_t updateFreq) {
  if (!_AddPanel(panel, name)) return false;

  return EAddPanelUpdateData(panel, updateFreq);
}

bool ELogger::EAddPanelNoUpdate(shared_ptr<ILoggerPanel> panel, const String &name) {
  return EAddPanel(panel, name, UINT_MAX);
}

bool ELogger::EAddPanelUpdateData(shared_ptr<ILoggerPanel> panel, uint32_t updateFreq) {
  {
    Lock lock(GetLock());

    PanelData data;
    data.panel = panel;

    data.updateFreq = updateFreq;
    data.timer = 0;

    data.bPrevVisible = false;

    listPanel_.push_back(data);
  }

  return true;
}

void ELogger::InsertOpenCommandInSystemMenu(HWND hWnd) {
  HMENU hMenu = ::GetSystemMenu(hWnd, FALSE);

  MENUITEMINFO mii;
  ZeroMemory(&mii, sizeof(MENUITEMINFO));
  mii.cbSize = sizeof(MENUITEMINFO);
  InsertMenuItem(hMenu, 0, 1, &mii);

  mii.fMask = MIIM_ID | MIIM_TYPE;
  mii.fType = MFT_STRING;
  mii.wID = MY_SYSCMD_OPEN;
  mii.dwTypeData = "Show LogWindow";

  InsertMenuItem(hMenu, 0, 1, &mii);
}

void ELogger::ResetDevice() { _ResetDevice(); }

ELogger::WindowThread::WindowThread(ELogger *logger) { _SetOuter(logger); }

void ELogger::WindowThread::_Run() {
  ELogger *logger = _GetOuter();
  logger->_Run();
}

//*******************************************************************
// EFpsController
//*******************************************************************
EFpsController::EFpsController() {
  DnhConfiguration *config = DnhConfiguration::GetInstance();
  int fpsType = config->fpsType;
  switch (fpsType) {
  case DnhConfiguration::FPS_NORMAL:
  case DnhConfiguration::FPS_1_2:
  case DnhConfiguration::FPS_1_3: {
    StaticFpsController *controller = new StaticFpsController();
    if (fpsType == DnhConfiguration::FPS_1_2)
      controller->SetSkipRate(2);
    else if (fpsType == DnhConfiguration::FPS_1_3)
      controller->SetSkipRate(3);
    controller_.reset(controller);
    break;
  }
  case DnhConfiguration::FPS_VARIABLE: {
    VariableFpsController *controller = new VariableFpsController();
    controller_.reset(controller);
  }
  }

  if (controller_ == nullptr) throw gstd::wexception("Invalid refresh rate mode.");

  SetFps(config->standardFps);
  fastModeKey_ = DIK_LCONTROL;
}

//*******************************************************************
// ETaskManager
//*******************************************************************
ETaskManager::ETaskManager() {
  timeSpentOnRender_ = 0;
  timeSpentOnWork_ = 0;
}

bool ETaskManager::Initialize() {
  InitializeFunctionDivision(TASK_WORK_PRI_MAX, TASK_RENDER_PRI_MAX);
  return true;
}

//*******************************************************************
// ETextureManager
//*******************************************************************
bool ETextureManager::Initialize() {
  bool res = TextureManager::Initialize();
  if (!res) throw gstd::wexception("ETextureManager: Failed to initialize TextureManager.");

  DirectGraphics *graphics = DirectGraphics::GetBase();
  {
    size_t rW = Math::GetNextPow2(graphics->GetScreenWidth());
    size_t rH = Math::GetNextPow2(graphics->GetScreenHeight());

    shared_ptr<Texture> texture(new Texture());
    if (!texture->CreateRenderTarget("__PRIMARY_BACKSURFACE__", rW, rH)) {
      throw gstd::wexception("ETextureManager: Failed to create back surface render target.");
    }

    graphics->SetDefaultBackBufferRenderTarget(texture->GetTextureData());
  }
  {
    size_t rW = Math::GetNextPow2(graphics->GetRenderScreenWidth() * 2);
    size_t rH = Math::GetNextPow2(graphics->GetRenderScreenHeight() * 2);

    String name = "__SECONDARY_BACKSURFACE__";

    shared_ptr<Texture> texture(new Texture());
    if (!texture->CreateRenderTarget(name, rW, rH)) {
      throw gstd::wexception("ETextureManager: Failed to create secondary backbuffer.");
    }

    Add(name, texture);
    EApplication::GetInstance()->SetSecondaryBackBuffer(texture);
  }
  {
    int failedIndex = -1;
    for (size_t iRender = 0; iRender < MAX_RESERVED_RENDERTARGET; iRender++) {
      String name = GetReservedRenderTargetName(iRender);
      shared_ptr<Texture> texture(new Texture());
      if (!texture->CreateRenderTarget(name)) {
        failedIndex = iRender;
        break;
      }
      Add(name, texture);
    }
    if (failedIndex >= 0) {
      String err =
          StringUtility::Format("ETextureManager: Failed to create reserved render target %d.", failedIndex);
      throw gstd::wexception(err);
      res = false;
    }
  }

  return res;
}

String ETextureManager::GetReservedRenderTargetName(int index) {
  return StringUtility::FormatToWide("__RESERVED_RENDER_TARGET__%d", index);
}
#endif

//*******************************************************************
// EDirectInput
//*******************************************************************
bool EDirectInput::Initialize(HWND hWnd) {
  padIndex_ = 0;

  system::VirtualKeyManager::Initialize(hWnd);

  ResetVirtualKeyMap();

  return true;
}

void EDirectInput::ResetVirtualKeyMap() {
  ClearKeyMap();

  DnhConfiguration *config = DnhConfiguration::GetInstance();

  for (auto key : {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_OK, KEY_CANCEL, KEY_SHOT, KEY_BOMB, KEY_SLOWMOVE,
                   KEY_USER1, KEY_USER2, KEY_PAUSE}) {
    AddKeyMap(key, config->getVirtualKey(key));
  }
}
