#include "source/GcLib/pch.h"

#include "GcLib/gstd/Logger.hpp"
#include "SDLInput.hpp"
#include "SDLWindow.hpp"

#include <SDL3/SDL.h>

using namespace system;
using namespace gstd;

//*******************************************************************
//SDLWindow
//*******************************************************************
SDLWindow::SDLWindow() {
}
SDLWindow::~SDLWindow() {
    Destroy();
}

bool SDLWindow::Initialize(const std::wstring& title, int w, int h, bool bResizable) {
    // Convert wide title to UTF-8
    int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, title.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string titleUtf8(utf8Len, '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, title.c_str(), -1, &titleUtf8[0], utf8Len, nullptr, nullptr);

    SDL_InitFlags initFlags = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
    if (!SDL_InitSubSystem(initFlags)) {
        Logger::WriteError(std::string("SDLWindow: SDL_InitSubSystem failed: ") + SDL_GetError());
        return false;
    }

    SDL_WindowFlags wndFlags = 0;
    if (bResizable) wndFlags |= SDL_WINDOW_RESIZABLE;

    width_ = w;
    height_ = h;

    window_ = SDL_CreateWindow(titleUtf8.c_str(), w, h, wndFlags);
    if (!window_) {
        Logger::WriteError(std::string("SDLWindow: SDL_CreateWindow failed: ") + SDL_GetError());
        return false;
    }

    SDL_ShowWindow(window_);

    bFocused_ = (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0;
    bQuitRequested_ = false;

    return true;
}

void SDLWindow::Destroy() {
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool SDLWindow::PollEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            bFocused_ = true;
            OnFocusGained();
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            bFocused_ = false;
            OnFocusLost();
            break;
        case SDL_EVENT_WINDOW_RESIZED:
            OnResized(event.window.data1, event.window.data2);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (auto* inp = SDLInput::GetBase())
                inp->AccumulateScroll(event.wheel.y);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (auto* inp = SDLInput::GetBase())
                inp->RefreshInputDevices();
            break;
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            OnQuit();
            break;
        default:
            break;
        }
    }
    return !bQuitRequested_;
}

HWND SDLWindow::GetHWND() {
    if (!window_) return nullptr;
    return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window_),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
}

void SDLWindow::SetTitle(const std::wstring& title) {
    if (!window_) return;
    int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, title.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string titleUtf8(utf8Len, '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, title.c_str(), -1, &titleUtf8[0], utf8Len, nullptr, nullptr);
    SDL_SetWindowTitle(window_, titleUtf8.c_str());
}

void SDLWindow::SetSize(int w, int h) {
    if (!window_) return;
    SDL_SetWindowSize(window_, w, h);
    width_ = w;
    height_ = h;
}

void SDLWindow::SetFullscreen(bool bFull) {
    if (!window_) return;
    SDL_SetWindowFullscreen(window_, bFull);
}
