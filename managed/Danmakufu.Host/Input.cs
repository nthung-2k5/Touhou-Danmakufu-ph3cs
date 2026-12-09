using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// Keyboard keys by their place on the keyboard, whatever the layout (USB HID scancodes): <see cref="Key.A"/> is the key that is
/// A on a US keyboard.
/// </summary>
public enum Key
{
    None = 0,
    A = 4, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num1 = 30, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Num0,
    Return = 40, Escape, Backspace, Tab, Space, Minus, Equal, LeftBracket, RightBracket, Backslash,
    Semicolon = 51, Apostrophe, Grave, Comma, Period, Slash, CapsLock,
    F1 = 58, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    PrintScreen = 70, ScrollLock, Pause, Insert, Home, PageUp, Delete, End, PageDown,
    Right = 79, Left, Down, Up,
    NumLock = 83, NumpadDivide, NumpadMultiply, NumpadMinus, NumpadPlus, NumpadEnter,
    Numpad1 = 89, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9, Numpad0, NumpadPeriod,
    LeftCtrl = 224, LeftShift, LeftAlt, LeftGui, RightCtrl, RightShift, RightAlt, RightGui,
}

/// <summary>The buttons of a gamepad. South is the bottom face button: A on an Xbox pad, Cross on a PlayStation one.</summary>
public enum GamepadButton
{
    None = -1,
    South = 0, East, West, North, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
    DpadUp, DpadDown, DpadLeft, DpadRight,
}

public enum MouseButton
{
    Left = 0,
    Right = 1,
    Middle = 2,
    X1 = 3,
    X2 = 4,
}

/// <summary>
/// The keyboard, the mouse and the virtual keys behind them (the old <c>GetKeyState</c>, <c>GetMouseX</c>, <c>AddVirtualKey</c> ...).
/// <para>
/// A virtual key is a button of the game - the arrows, Shot, Bomb ... - that a keyboard key and a gamepad button stand for. What the
/// keyboard and mouse say directly (<see cref="KeyState(Key)"/>, <see cref="MousePosition"/>) is <b>not recorded in replays</b>: a
/// stage that decides anything by it plays back differently. Use virtual keys for that, with <see cref="AddReplayTarget"/> for your own.
/// </para>
/// </summary>
public static class Input
{
    /// <summary>GetKeyState: a key of the keyboard itself. Not recorded in replays.</summary>
    public static KeyState KeyState(Key key) => (KeyState)Dnh_Input_GetKeyState((int)key);

    /// <summary>
    /// GetVirtualKeyState: a virtual key. For the keys of the stage this is what was recorded, while a replay plays (the keys behind
    /// <see cref="Actions"/>).
    /// </summary>
    public static KeyState VirtualKeyState(VirtualKey key) => (KeyState)Stg_Input_GetVirtualKeyState((int)key);

    /// <summary>GetMouseState: a mouse button. Not recorded in replays.</summary>
    public static KeyState MouseState(MouseButton button) => (KeyState)Dnh_Input_GetMouseState((int)button);

    /// <summary>
    /// GetMouseX / GetMouseY: where the mouse is in the picture the game draws (y down); outside it when the mouse is over the bars
    /// around the picture or off the window. Not recorded in replays.
    /// </summary>
    public static Vector2 MousePosition => new(Dnh_Input_GetMouseX(), Dnh_Input_GetMouseY());

    /// <summary>GetMouseMoveZ: how far the wheel turned this frame. Not recorded in replays.</summary>
    public static float MouseWheel => Dnh_Input_GetMouseMoveZ();

    /// <summary>
    /// SetVirtualKeyState: makes the key read as <paramref name="state"/> for the rest of this frame; from the next it is what the
    /// keyboard says again. Not recorded.
    /// </summary>
    public static void SetVirtualKeyState(VirtualKey key, KeyState state) => Dnh_Input_SetVirtualKeyState((int)key, (int)state);

    /// <summary>GetVirtualKeyMapping: what the virtual key is bound to (<see cref="Key.None"/> / <see cref="GamepadButton.None"/>: nothing).</summary>
    public static unsafe (Key Key, GamepadButton Button) GetBinding(VirtualKey key)
    {
        int* v = stackalloc int[2];
        if (Dnh_Input_GetVirtualKeyMapping((int)key, v) == 0) return (Key.None, GamepadButton.None);
        return (v[0] < 0 ? Key.None : (Key)v[0], (GamepadButton)v[1]);
    }

    /// <summary>
    /// AddVirtualKey: binds a virtual key to a keyboard key and a gamepad button. Number a key of your own from
    /// <see cref="VirtualKey.FirstStageKey"/> or <see cref="VirtualKey.FirstPlayerKey"/>; an engine key is rebound. The binding
    /// lasts until the game is closed.
    /// </summary>
    public static void Bind(VirtualKey key, Key keyboardKey, GamepadButton button = GamepadButton.None) =>
        Dnh_Input_AddVirtualKey((int)key, (int)keyboardKey, (int)button);

    /// <summary>
    /// AddReplayTargetVirtualKey: records the key in replays and plays it back from them, like the arrows and Shot. Up to 7 keys; they
    /// take their places in the order they are added, so add the same keys in the same order every time. False if the key is
    /// recorded already (as the engine's own are) or no place is left.
    /// </summary>
    public static bool AddReplayTarget(VirtualKey key) => Dnh_Input_AddReplayTargetVirtualKey((int)key) != 0;

    /// <summary>SetSkipModeKey: the key that runs the game fast while held (Left Ctrl at first; <see cref="Key.None"/> for none).</summary>
    public static void SetSkipKey(Key key) => Dnh_Input_SetSkipModeKey((int)key);
}
