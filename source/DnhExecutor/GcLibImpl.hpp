#pragma once

#include "../../GcLib/pch.h"

#include "../../Windowing/SDLWindow.hpp"
#include "Constant.hpp"

#if defined(DNH_PROJ_EXECUTOR)
#include "../Common/DnhGcLibImpl.hpp"

//*******************************************************************
// EApplication
//*******************************************************************
class EDirectGraphics;
class EApplication : public Singleton<EApplication>, public Application {
  friend Singleton;

protected:
  EDirectGraphics *ptrGraphics;

  bool bWindowFocused_;

  shared_ptr<Texture> secondaryBackBuffer_;

protected:
  void _RenderDisplay();

public:
  EApplication();
  ~EApplication();

  bool _Initialize();
  bool _Loop();
  bool _Finalize();

public:
  EDirectGraphics *GetPtrGraphics() { return ptrGraphics; }

  bool IsWindowFocused() { return bWindowFocused_; }

  void SetSecondaryBackBuffer(shared_ptr<Texture> texture) { secondaryBackBuffer_ = texture; }
};

//*******************************************************************
// EDirectGraphics
//*******************************************************************
class EDirectGraphics : public Singleton<EDirectGraphics>,
                        public DirectGraphicsPrimaryWindow,
                        public system::SDLWindow {
  friend Singleton<EDirectGraphics>;

protected:
  std::wstring defaultWindowTitle_;

protected:
  virtual LRESULT _WindowProcedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
  virtual void OnQuit() override {
    system::SDLWindow::OnQuit();
    End();
  }

public:
  EDirectGraphics();
  ~EDirectGraphics();

  virtual bool Initialize(const std::wstring &windowTitle);
  void SetRenderStateFor2D(BlendMode type);

  const std::wstring &GetDefaultWindowTitle() { return defaultWindowTitle_; }
  void SetWindowTitle(const std::wstring &title);

  // IsFocused checks the Win32 foreground window so input works with
  // whichever of the two transitional windows the user is focused on.
  virtual bool IsFocused() const override {
    HWND hFg = ::GetForegroundWindow();
    return hFg == const_cast<EDirectGraphics *>(this)->GetWindowHandle();
  }
};

#endif