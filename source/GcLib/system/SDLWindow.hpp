#pragma once
#include "../pch.h"

namespace system {

class SDLWindow {
protected:
    SDL_Window* window_ = nullptr;
    bool bFocused_ = false;
    bool bQuitRequested_ = false;
    int width_ = 0, height_ = 0;
public:
    SDLWindow();
    virtual ~SDLWindow();

    bool Initialize(const std::wstring& title, int w, int h, bool bResizable = true);
    void Destroy();

    bool PollEvents();  // pump SDL events; returns false when quit

    SDL_Window* GetSDLWindow() { return window_; }
    HWND GetHWND();     // SDL_PROP_WINDOW_WIN32_HWND_POINTER
    virtual bool IsFocused() const { return bFocused_; }
    bool IsQuitRequested() const { return bQuitRequested_; }

    void SetTitle(const std::wstring& title);
    void SetSize(int w, int h);
    void SetFullscreen(bool bFull);

    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }

protected:
    virtual void OnFocusGained() {}
    virtual void OnFocusLost() {}
    virtual void OnResized(int w, int h) { width_ = w; height_ = h; }
    virtual void OnQuit() { bQuitRequested_ = true; }
};

} // namespace system
