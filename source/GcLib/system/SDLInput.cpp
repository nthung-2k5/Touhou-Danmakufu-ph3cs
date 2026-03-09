#include "source/GcLib/pch.h"

#include "SDLInput.hpp"

#include "GcLib/gstd/Logger.hpp"

using namespace directx;
using namespace system;
using namespace gstd;

//*******************************************************************
//SDLInput — DIK → SDL_Scancode mapping table
//*******************************************************************

// 256-entry lookup table indexed by DIK code.
// Entries not listed default to SDL_SCANCODE_UNKNOWN (0).
static const SDL_Scancode s_dikToScancode[256] = {
    /* 0x00 */ SDL_SCANCODE_UNKNOWN,
    /* 0x01 DIK_ESCAPE     */ SDL_SCANCODE_ESCAPE,
    /* 0x02 DIK_1          */ SDL_SCANCODE_1,
    /* 0x03 DIK_2          */ SDL_SCANCODE_2,
    /* 0x04 DIK_3          */ SDL_SCANCODE_3,
    /* 0x05 DIK_4          */ SDL_SCANCODE_4,
    /* 0x06 DIK_5          */ SDL_SCANCODE_5,
    /* 0x07 DIK_6          */ SDL_SCANCODE_6,
    /* 0x08 DIK_7          */ SDL_SCANCODE_7,
    /* 0x09 DIK_8          */ SDL_SCANCODE_8,
    /* 0x0A DIK_9          */ SDL_SCANCODE_9,
    /* 0x0B DIK_0          */ SDL_SCANCODE_0,
    /* 0x0C DIK_MINUS      */ SDL_SCANCODE_MINUS,
    /* 0x0D DIK_EQUALS     */ SDL_SCANCODE_EQUALS,
    /* 0x0E DIK_BACK       */ SDL_SCANCODE_BACKSPACE,
    /* 0x0F DIK_TAB        */ SDL_SCANCODE_TAB,
    /* 0x10 DIK_Q          */ SDL_SCANCODE_Q,
    /* 0x11 DIK_W          */ SDL_SCANCODE_W,
    /* 0x12 DIK_E          */ SDL_SCANCODE_E,
    /* 0x13 DIK_R          */ SDL_SCANCODE_R,
    /* 0x14 DIK_T          */ SDL_SCANCODE_T,
    /* 0x15 DIK_Y          */ SDL_SCANCODE_Y,
    /* 0x16 DIK_U          */ SDL_SCANCODE_U,
    /* 0x17 DIK_I          */ SDL_SCANCODE_I,
    /* 0x18 DIK_O          */ SDL_SCANCODE_O,
    /* 0x19 DIK_P          */ SDL_SCANCODE_P,
    /* 0x1A DIK_LBRACKET   */ SDL_SCANCODE_LEFTBRACKET,
    /* 0x1B DIK_RBRACKET   */ SDL_SCANCODE_RIGHTBRACKET,
    /* 0x1C DIK_RETURN     */ SDL_SCANCODE_RETURN,
    /* 0x1D DIK_LCONTROL   */ SDL_SCANCODE_LCTRL,
    /* 0x1E DIK_A          */ SDL_SCANCODE_A,
    /* 0x1F DIK_S          */ SDL_SCANCODE_S,
    /* 0x20 DIK_D          */ SDL_SCANCODE_D,
    /* 0x21 DIK_F          */ SDL_SCANCODE_F,
    /* 0x22 DIK_G          */ SDL_SCANCODE_G,
    /* 0x23 DIK_H          */ SDL_SCANCODE_H,
    /* 0x24 DIK_J          */ SDL_SCANCODE_J,
    /* 0x25 DIK_K          */ SDL_SCANCODE_K,
    /* 0x26 DIK_L          */ SDL_SCANCODE_L,
    /* 0x27 DIK_SEMICOLON  */ SDL_SCANCODE_SEMICOLON,
    /* 0x28 DIK_APOSTROPHE */ SDL_SCANCODE_APOSTROPHE,
    /* 0x29 DIK_GRAVE      */ SDL_SCANCODE_GRAVE,
    /* 0x2A DIK_LSHIFT     */ SDL_SCANCODE_LSHIFT,
    /* 0x2B DIK_BACKSLASH  */ SDL_SCANCODE_BACKSLASH,
    /* 0x2C DIK_Z          */ SDL_SCANCODE_Z,
    /* 0x2D DIK_X          */ SDL_SCANCODE_X,
    /* 0x2E DIK_C          */ SDL_SCANCODE_C,
    /* 0x2F DIK_V          */ SDL_SCANCODE_V,
    /* 0x30 DIK_B          */ SDL_SCANCODE_B,
    /* 0x31 DIK_N          */ SDL_SCANCODE_N,
    /* 0x32 DIK_M          */ SDL_SCANCODE_M,
    /* 0x33 DIK_COMMA      */ SDL_SCANCODE_COMMA,
    /* 0x34 DIK_PERIOD     */ SDL_SCANCODE_PERIOD,
    /* 0x35 DIK_SLASH      */ SDL_SCANCODE_SLASH,
    /* 0x36 DIK_RSHIFT     */ SDL_SCANCODE_RSHIFT,
    /* 0x37 DIK_MULTIPLY   */ SDL_SCANCODE_KP_MULTIPLY,
    /* 0x38 DIK_LMENU      */ SDL_SCANCODE_LALT,
    /* 0x39 DIK_SPACE      */ SDL_SCANCODE_SPACE,
    /* 0x3A DIK_CAPITAL    */ SDL_SCANCODE_CAPSLOCK,
    /* 0x3B DIK_F1         */ SDL_SCANCODE_F1,
    /* 0x3C DIK_F2         */ SDL_SCANCODE_F2,
    /* 0x3D DIK_F3         */ SDL_SCANCODE_F3,
    /* 0x3E DIK_F4         */ SDL_SCANCODE_F4,
    /* 0x3F DIK_F5         */ SDL_SCANCODE_F5,
    /* 0x40 DIK_F6         */ SDL_SCANCODE_F6,
    /* 0x41 DIK_F7         */ SDL_SCANCODE_F7,
    /* 0x42 DIK_F8         */ SDL_SCANCODE_F8,
    /* 0x43 DIK_F9         */ SDL_SCANCODE_F9,
    /* 0x44 DIK_F10        */ SDL_SCANCODE_F10,
    /* 0x45 DIK_NUMLOCK    */ SDL_SCANCODE_NUMLOCKCLEAR,
    /* 0x46 DIK_SCROLL     */ SDL_SCANCODE_SCROLLLOCK,
    /* 0x47 DIK_NUMPAD7    */ SDL_SCANCODE_KP_7,
    /* 0x48 DIK_NUMPAD8    */ SDL_SCANCODE_KP_8,
    /* 0x49 DIK_NUMPAD9    */ SDL_SCANCODE_KP_9,
    /* 0x4A DIK_SUBTRACT   */ SDL_SCANCODE_KP_MINUS,
    /* 0x4B DIK_NUMPAD4    */ SDL_SCANCODE_KP_4,
    /* 0x4C DIK_NUMPAD5    */ SDL_SCANCODE_KP_5,
    /* 0x4D DIK_NUMPAD6    */ SDL_SCANCODE_KP_6,
    /* 0x4E DIK_ADD        */ SDL_SCANCODE_KP_PLUS,
    /* 0x4F DIK_NUMPAD1    */ SDL_SCANCODE_KP_1,
    /* 0x50 DIK_NUMPAD2    */ SDL_SCANCODE_KP_2,
    /* 0x51 DIK_NUMPAD3    */ SDL_SCANCODE_KP_3,
    /* 0x52 DIK_NUMPAD0    */ SDL_SCANCODE_KP_0,
    /* 0x53 DIK_DECIMAL    */ SDL_SCANCODE_KP_PERIOD,
    /* 0x54 */ SDL_SCANCODE_UNKNOWN,
    /* 0x55 */ SDL_SCANCODE_UNKNOWN,
    /* 0x56 */ SDL_SCANCODE_UNKNOWN,
    /* 0x57 DIK_F11        */ SDL_SCANCODE_F11,
    /* 0x58 DIK_F12        */ SDL_SCANCODE_F12,
    /* 0x59 */ SDL_SCANCODE_UNKNOWN,
    /* 0x5A */ SDL_SCANCODE_UNKNOWN,
    /* 0x5B */ SDL_SCANCODE_UNKNOWN,
    /* 0x5C */ SDL_SCANCODE_UNKNOWN,
    /* 0x5D */ SDL_SCANCODE_UNKNOWN,
    /* 0x5E */ SDL_SCANCODE_UNKNOWN,
    /* 0x5F */ SDL_SCANCODE_UNKNOWN,
    /* 0x60 */ SDL_SCANCODE_UNKNOWN,
    /* 0x61 */ SDL_SCANCODE_UNKNOWN,
    /* 0x62 */ SDL_SCANCODE_UNKNOWN,
    /* 0x63 */ SDL_SCANCODE_UNKNOWN,
    /* 0x64 DIK_F13        */ SDL_SCANCODE_F13,
    /* 0x65 DIK_F14        */ SDL_SCANCODE_F14,
    /* 0x66 DIK_F15        */ SDL_SCANCODE_F15,
    /* 0x67 */ SDL_SCANCODE_UNKNOWN,
    /* 0x68 */ SDL_SCANCODE_UNKNOWN,
    /* 0x69 */ SDL_SCANCODE_UNKNOWN,
    /* 0x6A */ SDL_SCANCODE_UNKNOWN,
    /* 0x6B */ SDL_SCANCODE_UNKNOWN,
    /* 0x6C */ SDL_SCANCODE_UNKNOWN,
    /* 0x6D */ SDL_SCANCODE_UNKNOWN,
    /* 0x6E */ SDL_SCANCODE_UNKNOWN,
    /* 0x6F */ SDL_SCANCODE_UNKNOWN,
    /* 0x70 DIK_KANA       */ SDL_SCANCODE_LANG3,
    /* 0x71 */ SDL_SCANCODE_UNKNOWN,
    /* 0x72 */ SDL_SCANCODE_UNKNOWN,
    /* 0x73 */ SDL_SCANCODE_UNKNOWN,
    /* 0x74 */ SDL_SCANCODE_UNKNOWN,
    /* 0x75 */ SDL_SCANCODE_UNKNOWN,
    /* 0x76 */ SDL_SCANCODE_UNKNOWN,
    /* 0x77 */ SDL_SCANCODE_UNKNOWN,
    /* 0x78 */ SDL_SCANCODE_UNKNOWN,
    /* 0x79 DIK_CONVERT    */ SDL_SCANCODE_LANG4,
    /* 0x7A */ SDL_SCANCODE_UNKNOWN,
    /* 0x7B DIK_NOCONVERT  */ SDL_SCANCODE_LANG5,
    /* 0x7C */ SDL_SCANCODE_UNKNOWN,
    /* 0x7D DIK_YEN        */ SDL_SCANCODE_INTERNATIONAL3,
    /* 0x7E */ SDL_SCANCODE_UNKNOWN,
    /* 0x7F */ SDL_SCANCODE_UNKNOWN,
    /* 0x80 */ SDL_SCANCODE_UNKNOWN,
    /* 0x81 */ SDL_SCANCODE_UNKNOWN,
    /* 0x82 */ SDL_SCANCODE_UNKNOWN,
    /* 0x83 */ SDL_SCANCODE_UNKNOWN,
    /* 0x84 */ SDL_SCANCODE_UNKNOWN,
    /* 0x85 */ SDL_SCANCODE_UNKNOWN,
    /* 0x86 */ SDL_SCANCODE_UNKNOWN,
    /* 0x87 */ SDL_SCANCODE_UNKNOWN,
    /* 0x88 */ SDL_SCANCODE_UNKNOWN,
    /* 0x89 */ SDL_SCANCODE_UNKNOWN,
    /* 0x8A */ SDL_SCANCODE_UNKNOWN,
    /* 0x8B */ SDL_SCANCODE_UNKNOWN,
    /* 0x8C */ SDL_SCANCODE_UNKNOWN,
    /* 0x8D DIK_NUMPADEQUALS */ SDL_SCANCODE_KP_EQUALS,
    /* 0x8E */ SDL_SCANCODE_UNKNOWN,
    /* 0x8F */ SDL_SCANCODE_UNKNOWN,
    /* 0x90 DIK_CIRCUMFLEX */ SDL_SCANCODE_UNKNOWN,
    /* 0x91 DIK_AT         */ SDL_SCANCODE_UNKNOWN,
    /* 0x92 DIK_COLON      */ SDL_SCANCODE_UNKNOWN,
    /* 0x93 DIK_UNDERLINE  */ SDL_SCANCODE_UNKNOWN,
    /* 0x94 DIK_KANJI      */ SDL_SCANCODE_LANG2,
    /* 0x95 DIK_STOP       */ SDL_SCANCODE_UNKNOWN,
    /* 0x96 DIK_AX         */ SDL_SCANCODE_UNKNOWN,
    /* 0x97 DIK_UNLABELED  */ SDL_SCANCODE_UNKNOWN,
    /* 0x98 */ SDL_SCANCODE_UNKNOWN,
    /* 0x99 */ SDL_SCANCODE_UNKNOWN,
    /* 0x9A */ SDL_SCANCODE_UNKNOWN,
    /* 0x9B */ SDL_SCANCODE_UNKNOWN,
    /* 0x9C DIK_NUMPADENTER */ SDL_SCANCODE_KP_ENTER,
    /* 0x9D DIK_RCONTROL   */ SDL_SCANCODE_RCTRL,
    /* 0x9E */ SDL_SCANCODE_UNKNOWN,
    /* 0x9F */ SDL_SCANCODE_UNKNOWN,
    /* 0xA0 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA1 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA2 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA3 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA5 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA7 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA8 */ SDL_SCANCODE_UNKNOWN,
    /* 0xA9 */ SDL_SCANCODE_UNKNOWN,
    /* 0xAA */ SDL_SCANCODE_UNKNOWN,
    /* 0xAB */ SDL_SCANCODE_UNKNOWN,
    /* 0xAC */ SDL_SCANCODE_UNKNOWN,
    /* 0xAD */ SDL_SCANCODE_UNKNOWN,
    /* 0xAE */ SDL_SCANCODE_UNKNOWN,
    /* 0xAF */ SDL_SCANCODE_UNKNOWN,
    /* 0xB0 */ SDL_SCANCODE_UNKNOWN,
    /* 0xB1 */ SDL_SCANCODE_UNKNOWN,
    /* 0xB2 */ SDL_SCANCODE_UNKNOWN,
    /* 0xB3 DIK_NUMPADCOMMA */ SDL_SCANCODE_KP_COMMA,
    /* 0xB4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xB5 DIK_DIVIDE     */ SDL_SCANCODE_KP_DIVIDE,
    /* 0xB6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xB7 DIK_SYSRQ      */ SDL_SCANCODE_SYSREQ,
    /* 0xB8 DIK_RMENU      */ SDL_SCANCODE_RALT,
    /* 0xB9 */ SDL_SCANCODE_UNKNOWN,
    /* 0xBA */ SDL_SCANCODE_UNKNOWN,
    /* 0xBB */ SDL_SCANCODE_UNKNOWN,
    /* 0xBC */ SDL_SCANCODE_UNKNOWN,
    /* 0xBD */ SDL_SCANCODE_UNKNOWN,
    /* 0xBE */ SDL_SCANCODE_UNKNOWN,
    /* 0xBF */ SDL_SCANCODE_UNKNOWN,
    /* 0xC0 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC1 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC2 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC3 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC5 DIK_PAUSE      */ SDL_SCANCODE_PAUSE,
    /* 0xC6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xC7 DIK_HOME       */ SDL_SCANCODE_HOME,
    /* 0xC8 DIK_UP         */ SDL_SCANCODE_UP,
    /* 0xC9 DIK_PRIOR      */ SDL_SCANCODE_PAGEUP,
    /* 0xCA */ SDL_SCANCODE_UNKNOWN,
    /* 0xCB DIK_LEFT       */ SDL_SCANCODE_LEFT,
    /* 0xCC */ SDL_SCANCODE_UNKNOWN,
    /* 0xCD DIK_RIGHT      */ SDL_SCANCODE_RIGHT,
    /* 0xCE */ SDL_SCANCODE_UNKNOWN,
    /* 0xCF DIK_END        */ SDL_SCANCODE_END,
    /* 0xD0 DIK_DOWN       */ SDL_SCANCODE_DOWN,
    /* 0xD1 DIK_NEXT       */ SDL_SCANCODE_PAGEDOWN,
    /* 0xD2 DIK_INSERT     */ SDL_SCANCODE_INSERT,
    /* 0xD3 DIK_DELETE     */ SDL_SCANCODE_DELETE,
    /* 0xD4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xD5 */ SDL_SCANCODE_UNKNOWN,
    /* 0xD6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xD7 */ SDL_SCANCODE_UNKNOWN,
    /* 0xD8 */ SDL_SCANCODE_UNKNOWN,
    /* 0xD9 */ SDL_SCANCODE_UNKNOWN,
    /* 0xDA */ SDL_SCANCODE_UNKNOWN,
    /* 0xDB DIK_LWIN       */ SDL_SCANCODE_LGUI,
    /* 0xDC DIK_RWIN       */ SDL_SCANCODE_RGUI,
    /* 0xDD DIK_APPS       */ SDL_SCANCODE_APPLICATION,
    /* 0xDE DIK_POWER      */ SDL_SCANCODE_POWER,
    /* 0xDF DIK_SLEEP      */ SDL_SCANCODE_SLEEP,
    /* 0xE0 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE1 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE2 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE3 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE5 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE7 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE8 */ SDL_SCANCODE_UNKNOWN,
    /* 0xE9 */ SDL_SCANCODE_UNKNOWN,
    /* 0xEA */ SDL_SCANCODE_UNKNOWN,
    /* 0xEB */ SDL_SCANCODE_UNKNOWN,
    /* 0xEC */ SDL_SCANCODE_UNKNOWN,
    /* 0xED */ SDL_SCANCODE_UNKNOWN,
    /* 0xEE */ SDL_SCANCODE_UNKNOWN,
    /* 0xEF */ SDL_SCANCODE_UNKNOWN,
    /* 0xF0 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF1 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF2 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF3 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF4 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF5 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF6 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF7 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF8 */ SDL_SCANCODE_UNKNOWN,
    /* 0xF9 */ SDL_SCANCODE_UNKNOWN,
    /* 0xFA */ SDL_SCANCODE_UNKNOWN,
    /* 0xFB */ SDL_SCANCODE_UNKNOWN,
    /* 0xFC */ SDL_SCANCODE_UNKNOWN,
    /* 0xFD */ SDL_SCANCODE_UNKNOWN,
    /* 0xFE */ SDL_SCANCODE_UNKNOWN,
    /* 0xFF */ SDL_SCANCODE_UNKNOWN,
};

//*******************************************************************
//SDLInput
//*******************************************************************
SDLInput* SDLInput::thisBase_ = nullptr;

SDLInput::SDLInput() {
    memset(bufKey_, 0, sizeof(bufKey_));
    memset(bufMouse_, 0, sizeof(bufMouse_));
}
SDLInput::~SDLInput() {
    if (this != thisBase_) return;

    for (auto* pad : gamepads_)
        SDL_CloseGamepad(pad);
    gamepads_.clear();
    bufPad_.clear();

    SDL_QuitSubSystem(SDL_INIT_EVENTS | SDL_INIT_GAMEPAD);

    thisBase_ = nullptr;
}

bool SDLInput::Initialize(HWND hWnd) {
    if (thisBase_) return false;

    Logger::WriteTop("SDLInput: Initializing.");

    // Initialize events + gamepad subsystems. VIDEO may already be up (via SDLWindow).
    if (!SDL_InitSubSystem(SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
        Logger::WriteError(std::string("SDLInput: SDL_InitSubSystem failed: ") + SDL_GetError());
    }

    RefreshInputDevices();

    thisBase_ = this;
    Logger::WriteTop("SDLInput: Initialized.");
    return true;
}

void SDLInput::RefreshInputDevices() {
    for (auto* pad : gamepads_)
        SDL_CloseGamepad(pad);
    gamepads_.clear();
    bufPad_.clear();

    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids) {
        int openCount = std::min(count, static_cast<int>(MAX_JOYPAD));
        for (int i = 0; i < openCount; ++i) {
            SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]);
            if (pad) {
                gamepads_.push_back(pad);
                bufPad_.push_back(std::vector<DIKeyState>(MAX_PAD_STATE, KEY_FREE));
            }
        }
        SDL_free(ids);
    }
}

SDL_Scancode SDLInput::_DikToScancode(int16_t dikCode) {
    if (dikCode < 0 || dikCode >= 256) return SDL_SCANCODE_UNKNOWN;
    return s_dikToScancode[dikCode];
}

DIKeyState SDLInput::_Advance(DIKeyState prev, bool bPressed) {
    if (bPressed) {
        return (prev == KEY_HOLD || prev == KEY_PUSH) ? KEY_HOLD : KEY_PUSH;
    }
    else {
        return (prev == KEY_FREE || prev == KEY_PULL) ? KEY_FREE : KEY_PULL;
    }
}

void SDLInput::Update() {
    // Pump events so keyboard state is current (needed when no SDLWindow::PollEvents is called)
    SDL_PumpEvents();

    // Reset the scroll delta from the PREVIOUS frame before processing new events.
    // AccumulateScroll() may have been called (from SDLWindow::PollEvents) with this frame's
    // wheel events already, so we capture and store that value first.
    float scrollThisFrame = mouseScrollDelta_;
    mouseScrollDelta_ = 0;

    // Keyboard
    int numKeys = 0;
    const bool* keyState = SDL_GetKeyboardState(&numKeys);
    for (int dik = 0; dik < MAX_KEY; ++dik) {
        SDL_Scancode sc = _DikToScancode((int16_t)dik);
        bool pressed = (sc != SDL_SCANCODE_UNKNOWN && sc < numKeys) ? keyState[sc] : false;
        bufKey_[dik] = _Advance(bufKey_[dik], pressed);
    }

    // Mouse
    float mx, my;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mx, &my);
    mouseX_ = mx;
    mouseY_ = my;
    SDL_GetRelativeMouseState(&mouseDeltaX_, &mouseDeltaY_);

    bufMouse_[0] = _Advance(bufMouse_[0], (buttons & SDL_BUTTON_LMASK) != 0);
    bufMouse_[1] = _Advance(bufMouse_[1], (buttons & SDL_BUTTON_RMASK) != 0);
    bufMouse_[2] = _Advance(bufMouse_[2], (buttons & SDL_BUTTON_MMASK) != 0);

    // Expose this frame's scroll so GetMouseMoveZ() returns the correct value.
    // AccumulateScroll() may also add to mouseScrollDelta_ during PollEvents; we add
    // back what was accumulated before Update() was entered.
    mouseScrollDelta_ += scrollThisFrame;

    // Gamepad
    for (size_t i = 0; i < gamepads_.size(); ++i) {
        SDL_Gamepad* pad = gamepads_[i];
        auto& padBuf = bufPad_[i];

        constexpr Sint16 THRESHOLD = 8000;
        Sint16 lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
        Sint16 ly = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        padBuf[PAD_ANALOG_LEFT]  = _Advance(padBuf[PAD_ANALOG_LEFT],  lx < -THRESHOLD);
        padBuf[PAD_ANALOG_RIGHT] = _Advance(padBuf[PAD_ANALOG_RIGHT], lx >  THRESHOLD);
        padBuf[PAD_ANALOG_UP]    = _Advance(padBuf[PAD_ANALOG_UP],    ly < -THRESHOLD);
        padBuf[PAD_ANALOG_DOWN]  = _Advance(padBuf[PAD_ANALOG_DOWN],  ly >  THRESHOLD);

        padBuf[PAD_D_LEFT]  = _Advance(padBuf[PAD_D_LEFT],  SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        padBuf[PAD_D_RIGHT] = _Advance(padBuf[PAD_D_RIGHT], SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
        padBuf[PAD_D_UP]    = _Advance(padBuf[PAD_D_UP],    SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP));
        padBuf[PAD_D_DOWN]  = _Advance(padBuf[PAD_D_DOWN],  SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN));

        static constexpr SDL_GamepadButton btnMap[] = {
            SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
            SDL_GAMEPAD_BUTTON_WEST,  SDL_GAMEPAD_BUTTON_NORTH,
            SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
        };
        for (int b = 0; b < 8; ++b)
            padBuf[PAD_0 + b] = _Advance(padBuf[PAD_0 + b], SDL_GetGamepadButton(pad, btnMap[b]));
    }
}

DIKeyState SDLInput::GetKeyState(int16_t dikCode) {
    if (dikCode < 0 || dikCode >= MAX_KEY) return KEY_FREE;
    return bufKey_[dikCode];
}
DIKeyState SDLInput::GetMouseState(int16_t button) {
    if (button < 0 || button >= MAX_MOUSE_BUTTON) return KEY_FREE;
    return bufMouse_[button];
}
DIKeyState SDLInput::GetPadState(int16_t padNo, int16_t button) {
    if (padNo < 0 || (size_t)padNo >= bufPad_.size()) return KEY_FREE;
    if (button < 0 || (size_t)button >= bufPad_[padNo].size()) return KEY_FREE;
    return bufPad_[padNo][button];
}

POINT SDLInput::GetMousePosition() {
    return { (LONG)mouseX_, (LONG)mouseY_ };
}

void SDLInput::ResetInputState() {
    ResetKeyState();
    ResetMouseState();
    ResetPadState();
}
void SDLInput::ResetKeyState() {
    for (int i = 0; i < MAX_KEY; ++i)
        bufKey_[i] = KEY_FREE;
}
void SDLInput::ResetMouseState() {
    for (int i = 0; i < MAX_MOUSE_BUTTON; ++i)
        bufMouse_[i] = KEY_FREE;
}
void SDLInput::ResetPadState(int16_t padIndex) {
    if (padIndex < 0) {
        for (auto& pad : bufPad_)
            for (auto& s : pad)
                s = KEY_FREE;
    }
    else if ((size_t)padIndex < bufPad_.size()) {
        for (auto& s : bufPad_[padIndex])
            s = KEY_FREE;
    }
}

//*******************************************************************
//VirtualKey
//*******************************************************************
VirtualKey::VirtualKey(int16_t keyboard, int16_t padIndex, int16_t padButton) {
    keyboard_ = keyboard;
    padIndex_ = padIndex;
    padButton_ = padButton;
    state_ = KEY_FREE;
}

//*******************************************************************
//VirtualKeyManager
//*******************************************************************
VirtualKeyManager::VirtualKeyManager() {}
VirtualKeyManager::~VirtualKeyManager() {}

void VirtualKeyManager::Update() {
    SDLInput::Update();
    for (auto& [id, vk] : mapKey_) {
        DIKeyState state = _GetVirtualKeyState(id);
        vk->SetKeyState(state);
    }
}
void VirtualKeyManager::ClearKeyState() {
    SDLInput::ResetInputState();
    for (auto& [id, vk] : mapKey_)
        vk->SetKeyState(KEY_FREE);
}

DIKeyState VirtualKeyManager::_GetVirtualKeyState(int16_t id) {
    auto itrFind = mapKey_.find(id);
    if (itrFind == mapKey_.end()) return KEY_FREE;

    std::shared_ptr<VirtualKey> key = itrFind->second;

    DIKeyState res = KEY_FREE;
    if (key->keyboard_ >= 0 && key->keyboard_ < MAX_KEY)
        res = bufKey_[key->keyboard_];
    if (res == KEY_FREE) {
        int16_t indexPad = key->padIndex_;
        if (indexPad >= 0 && (size_t)indexPad < bufPad_.size()) {
            if (key->padButton_ >= 0 && (size_t)key->padButton_ < bufPad_[indexPad].size())
                res = bufPad_[indexPad][key->padButton_];
        }
    }
    return res;
}

DIKeyState VirtualKeyManager::GetVirtualKeyState(int16_t id) {
    std::shared_ptr<VirtualKey> key = GetVirtualKey(id);
    return key ? key->GetKeyState() : KEY_FREE;
}

std::shared_ptr<VirtualKey> VirtualKeyManager::GetVirtualKey(int16_t id) {
    auto itrFind = mapKey_.find(id);
    if (itrFind == mapKey_.end()) return nullptr;
    return itrFind->second;
}

bool VirtualKeyManager::IsTargetKeyCode(int16_t keyCode) {
    for (auto& [_, key] : mapKey_) {
        if (keyCode == key->GetKeyCode())
            return true;
    }
    return false;
}

#if defined(DNH_PROJ_EXECUTOR)
//*******************************************************************
//KeyReplayManager
//*******************************************************************
KeyReplayManager::KeyReplayManager(VirtualKeyManager* input) {
    frame_ = 0;
    input_ = input;
    state_ = STATE_RECORD;
}

void KeyReplayManager::_AddData(ReplayData&& data) {
    auto itrFind = mapReplayData_.find(data.frame);
    if (itrFind != mapReplayData_.end()) {
        itrFind->second.push_back(MOVE(data));
    }
    else {
        std::vector<ReplayData> listData;
        listData.push_back(MOVE(data));
        mapReplayData_.insert({ data.frame, listData });
    }
}

void KeyReplayManager::AddTarget(int16_t key) {
    mapKeyTarget_[key] = KEY_FREE;
}

void KeyReplayManager::Update() {
    if (state_ == STATE_RECORD) {
        if (frame_ == 0) {
            for (auto& [idKey, state] : mapKeyTarget_) {
                state = input_->GetVirtualKeyState(idKey);
                ReplayData data = { idKey, frame_, state };
                _AddData(MOVE(data));
            }
        }
        else {
            for (auto& [idKey, oldState] : mapKeyTarget_) {
                DIKeyState currentState = input_->GetVirtualKeyState(idKey);
                if (currentState != oldState) {
                    ReplayData data = { idKey, frame_, currentState };
                    _AddData(MOVE(data));
                    oldState = currentState;
                }
            }
        }
    }
    else if (state_ == STATE_REPLAY) {
        auto itrCurrentFrame = mapReplayData_.find(frame_);
        if (itrCurrentFrame != mapReplayData_.end()) {
            for (auto& keyData : itrCurrentFrame->second)
                mapKeyTarget_[keyData.id] = keyData.state;
        }
        for (auto& [idKey, state] : mapKeyTarget_) {
            auto vk = input_->GetVirtualKey(idKey);
            if (vk) vk->SetKeyState(state);
        }
    }
    ++frame_;
}

bool KeyReplayManager::IsTargetKeyCode(int16_t key) {
    for (auto& [idKey, state] : mapKeyTarget_) {
        std::shared_ptr<VirtualKey> vKey = input_->GetVirtualKey(idKey);
        if (vKey && key == vKey->GetKeyCode())
            return true;
    }
    return false;
}

void KeyReplayManager::ReadRecord(RecordBuffer& record) {
    if (auto data = record.GetRecordAs<uint32_t>("count")) {
        auto countReplayData = *data;
        ByteBuffer buffer(sizeof(ReplayData) * countReplayData);
        record.GetRecord("data", buffer.GetPointer(), buffer.GetSize());
        for (size_t iRec = 0; iRec < countReplayData; ++iRec) {
            ReplayData data{};
            buffer.Read(&data, sizeof(ReplayData));
            _AddData(MOVE(data));
        }
    }
}
void KeyReplayManager::WriteRecord(RecordBuffer& record) {
    std::vector<ReplayData> listDataFlatten;
    for (auto& [_, listData] : mapReplayData_)
        listDataFlatten.insert(listDataFlatten.end(), listData.begin(), listData.end());

    record.SetRecord<uint32_t>("count", listDataFlatten.size());

    ByteBuffer buffer;
    for (auto& data : listDataFlatten)
        buffer.Write(&data, sizeof(ReplayData));
    record.SetRecord("data", buffer.GetPointer(), buffer.GetSize());
}

#endif  // DNH_PROJ_EXECUTOR
