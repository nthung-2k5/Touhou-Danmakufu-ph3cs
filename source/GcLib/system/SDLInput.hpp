#pragma once
#include "../directx/DxTypes.hpp" // for DIKeyState, KEY_FREE/PUSH/HOLD/PULL
#include "../pch.h"
#include "GcLib/gstd/File.hpp"

// ---------------------------------------------------------------------------
// DIK_ key code constants — same numeric values as DirectInput, defined here
// so that files using DIK_ codes continue to compile after dinput.h removal.
// ---------------------------------------------------------------------------
#ifndef DIK_ESCAPE
#define DIK_ESCAPE          0x01
#define DIK_1               0x02
#define DIK_2               0x03
#define DIK_3               0x04
#define DIK_4               0x05
#define DIK_5               0x06
#define DIK_6               0x07
#define DIK_7               0x08
#define DIK_8               0x09
#define DIK_9               0x0A
#define DIK_0               0x0B
#define DIK_MINUS           0x0C
#define DIK_EQUALS          0x0D
#define DIK_BACK            0x0E
#define DIK_TAB             0x0F
#define DIK_Q               0x10
#define DIK_W               0x11
#define DIK_E               0x12
#define DIK_R               0x13
#define DIK_T               0x14
#define DIK_Y               0x15
#define DIK_U               0x16
#define DIK_I               0x17
#define DIK_O               0x18
#define DIK_P               0x19
#define DIK_LBRACKET        0x1A
#define DIK_RBRACKET        0x1B
#define DIK_RETURN          0x1C
#define DIK_LCONTROL        0x1D
#define DIK_A               0x1E
#define DIK_S               0x1F
#define DIK_D               0x20
#define DIK_F               0x21
#define DIK_G               0x22
#define DIK_H               0x23
#define DIK_J               0x24
#define DIK_K               0x25
#define DIK_L               0x26
#define DIK_SEMICOLON       0x27
#define DIK_APOSTROPHE      0x28
#define DIK_GRAVE           0x29
#define DIK_LSHIFT          0x2A
#define DIK_BACKSLASH       0x2B
#define DIK_Z               0x2C
#define DIK_X               0x2D
#define DIK_C               0x2E
#define DIK_V               0x2F
#define DIK_B               0x30
#define DIK_N               0x31
#define DIK_M               0x32
#define DIK_COMMA           0x33
#define DIK_PERIOD          0x34
#define DIK_SLASH           0x35
#define DIK_RSHIFT          0x36
#define DIK_MULTIPLY        0x37
#define DIK_LMENU           0x38
#define DIK_SPACE           0x39
#define DIK_CAPITAL         0x3A
#define DIK_F1              0x3B
#define DIK_F2              0x3C
#define DIK_F3              0x3D
#define DIK_F4              0x3E
#define DIK_F5              0x3F
#define DIK_F6              0x40
#define DIK_F7              0x41
#define DIK_F8              0x42
#define DIK_F9              0x43
#define DIK_F10             0x44
#define DIK_NUMLOCK         0x45
#define DIK_SCROLL          0x46
#define DIK_NUMPAD7         0x47
#define DIK_NUMPAD8         0x48
#define DIK_NUMPAD9         0x49
#define DIK_SUBTRACT        0x4A
#define DIK_NUMPAD4         0x4B
#define DIK_NUMPAD5         0x4C
#define DIK_NUMPAD6         0x4D
#define DIK_ADD             0x4E
#define DIK_NUMPAD1         0x4F
#define DIK_NUMPAD2         0x50
#define DIK_NUMPAD3         0x51
#define DIK_NUMPAD0         0x52
#define DIK_DECIMAL         0x53
#define DIK_F11             0x57
#define DIK_F12             0x58
#define DIK_F13             0x64
#define DIK_F14             0x65
#define DIK_F15             0x66
#define DIK_KANA            0x70
#define DIK_CONVERT         0x79
#define DIK_NOCONVERT       0x7B
#define DIK_YEN             0x7D
#define DIK_NUMPADEQUALS    0x8D
#define DIK_CIRCUMFLEX      0x90
#define DIK_AT              0x91
#define DIK_COLON           0x92
#define DIK_UNDERLINE       0x93
#define DIK_KANJI           0x94
#define DIK_STOP            0x95
#define DIK_AX              0x96
#define DIK_UNLABELED       0x97
#define DIK_NUMPADENTER     0x9C
#define DIK_RCONTROL        0x9D
#define DIK_NUMPADCOMMA     0xB3
#define DIK_DIVIDE          0xB5
#define DIK_SYSRQ           0xB7
#define DIK_RMENU           0xB8
#define DIK_PAUSE           0xC5
#define DIK_HOME            0xC7
#define DIK_UP              0xC8
#define DIK_PRIOR           0xC9
#define DIK_LEFT            0xCB
#define DIK_RIGHT           0xCD
#define DIK_END             0xCF
#define DIK_DOWN            0xD0
#define DIK_NEXT            0xD1
#define DIK_INSERT          0xD2
#define DIK_DELETE          0xD3
#define DIK_LWIN            0xDB
#define DIK_RWIN            0xDC
#define DIK_APPS            0xDD
#define DIK_POWER           0xDE
#define DIK_SLEEP           0xDF
#endif  // DIK_ESCAPE

namespace system {

class VirtualKeyManager;

//*******************************************************************
//SDLInput
//*******************************************************************
class SDLInput {
    static SDLInput* thisBase_;
public:
    enum {
        MAX_JOYPAD = 4,
        MAX_KEY = 256,
        MAX_MOUSE_BUTTON = 4,
        MAX_PAD_BUTTON = 16,
        MAX_PAD_STATE = 32,

        PAD_ANALOG_LEFT = 0,
        PAD_ANALOG_RIGHT,
        PAD_ANALOG_UP,
        PAD_ANALOG_DOWN,
        PAD_D_LEFT = 4,
        PAD_D_RIGHT,
        PAD_D_UP,
        PAD_D_DOWN,
        PAD_0 = 8,
        PAD_1, PAD_2, PAD_3, PAD_4, PAD_5, PAD_6, PAD_7,
        PAD_8, PAD_9, PAD_10, PAD_11, PAD_12, PAD_13, PAD_14, PAD_15,
    };

protected:
    directx::DIKeyState bufKey_[MAX_KEY] = {};
    directx::DIKeyState bufMouse_[MAX_MOUSE_BUTTON] = {};
    std::vector<std::vector<directx::DIKeyState>> bufPad_;
    std::vector<SDL_Gamepad*> gamepads_;

    float mouseX_ = 0, mouseY_ = 0;
    float mouseDeltaX_ = 0, mouseDeltaY_ = 0;
    float mouseScrollDelta_ = 0;

    static SDL_Scancode _DikToScancode(int16_t dikCode);
    static directx::DIKeyState _Advance(directx::DIKeyState prev, bool bPressed);
public:
    SDLInput();
    virtual ~SDLInput();

    static SDLInput* GetBase() { return thisBase_; }

    virtual bool Initialize(HWND hWnd = nullptr);
    virtual void Update();

    void UnacquireInputDevices() {}
    void RefreshInputDevices();

    // Scroll delta accumulation called from SDLWindow::PollEvents
    void AccumulateScroll(float dy) { mouseScrollDelta_ += dy; }

    directx::DIKeyState GetKeyState(int16_t dikCode);
    directx::DIKeyState GetMouseState(int16_t button);
    directx::DIKeyState GetPadState(int16_t padNo, int16_t button);

    LONG GetMouseMoveX() { return (LONG)mouseDeltaX_; }
    LONG GetMouseMoveY() { return (LONG)mouseDeltaY_; }
    LONG GetMouseMoveZ() { return (LONG)mouseScrollDelta_; }
    POINT GetMousePosition();

    void ResetInputState();
    void ResetMouseState();
    void ResetKeyState();
    void ResetPadState(int16_t padIndex = -1);
    void ClearKeyState() { ResetInputState(); }

    size_t GetPadDeviceCount() { return gamepads_.size(); }
};

//*******************************************************************
//VirtualKey
//*******************************************************************
class VirtualKey {
    friend VirtualKeyManager;

    int16_t keyboard_;
    int16_t padIndex_;
    int16_t padButton_;
    directx::DIKeyState state_;
public:
    VirtualKey(int16_t keyboard, int16_t padIndex, int16_t padButton);
    virtual ~VirtualKey() {}

    directx::DIKeyState GetKeyState() { return state_; }
    void SetKeyState(directx::DIKeyState state) { state_ = state; }

    int16_t GetKeyCode() { return keyboard_; }
    void SetKeyCode(int16_t code) { keyboard_ = code; }
    int16_t GetPadIndex() { return padIndex_; }
    void SetPadIndex(int16_t index) { padIndex_ = index; }
    int16_t GetPadButton() { return padButton_; }
    void SetPadButton(int16_t button) { padButton_ = button; }
};

//*******************************************************************
//VirtualKeyManager
//*******************************************************************
class VirtualKeyManager : public SDLInput {
protected:
    std::map<int16_t, std::shared_ptr<VirtualKey>> mapKey_;

    directx::DIKeyState _GetVirtualKeyState(int16_t id);
public:
    VirtualKeyManager();
    ~VirtualKeyManager();

    virtual void Update();
    void ClearKeyState();

    void AddKeyMap(int16_t id, std::shared_ptr<VirtualKey> key) { mapKey_[id] = key; }
    void DeleteKeyMap(int16_t id) { mapKey_.erase(id); }
    void ClearKeyMap() { mapKey_.clear(); }
    directx::DIKeyState GetVirtualKeyState(int16_t id);
    std::shared_ptr<VirtualKey> GetVirtualKey(int16_t id);
    bool IsTargetKeyCode(int16_t key);
};

#if defined(DNH_PROJ_EXECUTOR)
//*******************************************************************
//KeyReplayManager
//*******************************************************************
class KeyReplayManager {
public:
    enum { STATE_RECORD, STATE_REPLAY };
protected:
#pragma pack(push, 2)
    struct ReplayData {
        int16_t id;
        uint32_t frame;
        directx::DIKeyState state;
    };
#pragma pack(pop)

    int state_;
    uint32_t frame_;
    std::map<int16_t, directx::DIKeyState> mapKeyTarget_;
    std::map<uint32_t, std::vector<ReplayData>> mapReplayData_;
    VirtualKeyManager* input_;
private:
    void _AddData(ReplayData&& data);
public:
    KeyReplayManager(VirtualKeyManager* input);
    virtual ~KeyReplayManager() {}

    void SetManageState(int state) { state_ = state; }
    void AddTarget(int16_t key);
    bool IsTargetKeyCode(int16_t key);

    void Update();
    void ReadRecord(gstd::RecordBuffer& record);
    void WriteRecord(gstd::RecordBuffer& record);
};
#endif

} // namespace system
