
#include "GcLibImpl.hpp"

//*******************************************************************
// WinMain
//*******************************************************************
int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
  HWND handleWindow = nullptr;

  try {
    logger->Initialize(config->bLogFile_, config->bLogWindow_);

    EPathProperty::CreateInstance();

    EApplication *app = EApplication::CreateInstance();

    app->Initialize();

    if (app->IsRun()) {
      bool bInit = app->_Initialize();
      if (!bInit) throw gstd::wexception("Initialization failure.");
      handleWindow = app->GetPtrGraphics()->GetAttachedWindowHandle();

      app->Run();

      bool bFinalize = app->_Finalize();
      if (!bFinalize) throw gstd::wexception("Finalization failure.");
    }
  } catch (std::exception &e) {
    MessageBox(handleWindow, StringUtility::ConvertMultiToWide(e.what()).c_str(), "Unexpected Error",
               MB_ICONERROR | MB_APPLMODAL | MB_OK);
  } catch (gstd::wexception &e) {
    MessageBox(handleWindow, e.what(), "Engine Error", MB_ICONERROR | MB_APPLMODAL | MB_OK);
  }

  return 0;
}
