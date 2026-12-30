using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// Keyboard keys by their place on the keyboard, whatever the layout (USB HID scancodes): <see cref="Key.A"/> is the key that is
/// A on a US keyboard.
/// </summary>
public enum Key
{
    /// <summary>No key.</summary>
    None = 0,
    /// <summary>The key that is A on a US keyboard.</summary>
    A = 4,
    /// <summary>The key that is B on a US keyboard.</summary>
    B,
    /// <summary>The key that is C on a US keyboard.</summary>
    C,
    /// <summary>The key that is D on a US keyboard.</summary>
    D,
    /// <summary>The key that is E on a US keyboard.</summary>
    E,
    /// <summary>The key that is F on a US keyboard.</summary>
    F,
    /// <summary>The key that is G on a US keyboard.</summary>
    G,
    /// <summary>The key that is H on a US keyboard.</summary>
    H,
    /// <summary>The key that is I on a US keyboard.</summary>
    I,
    /// <summary>The key that is J on a US keyboard.</summary>
    J,
    /// <summary>The key that is K on a US keyboard.</summary>
    K,
    /// <summary>The key that is L on a US keyboard.</summary>
    L,
    /// <summary>The key that is M on a US keyboard.</summary>
    M,
    /// <summary>The key that is N on a US keyboard.</summary>
    N,
    /// <summary>The key that is O on a US keyboard.</summary>
    O,
    /// <summary>The key that is P on a US keyboard.</summary>
    P,
    /// <summary>The key that is Q on a US keyboard.</summary>
    Q,
    /// <summary>The key that is R on a US keyboard.</summary>
    R,
    /// <summary>The key that is S on a US keyboard.</summary>
    S,
    /// <summary>The key that is T on a US keyboard.</summary>
    T,
    /// <summary>The key that is U on a US keyboard.</summary>
    U,
    /// <summary>The key that is V on a US keyboard.</summary>
    V,
    /// <summary>The key that is W on a US keyboard.</summary>
    W,
    /// <summary>The key that is X on a US keyboard.</summary>
    X,
    /// <summary>The key that is Y on a US keyboard.</summary>
    Y,
    /// <summary>The key that is Z on a US keyboard.</summary>
    Z,
    /// <summary>The 1 key of the top row.</summary>
    Num1 = 30,
    /// <summary>The 2 key of the top row.</summary>
    Num2,
    /// <summary>The 3 key of the top row.</summary>
    Num3,
    /// <summary>The 4 key of the top row.</summary>
    Num4,
    /// <summary>The 5 key of the top row.</summary>
    Num5,
    /// <summary>The 6 key of the top row.</summary>
    Num6,
    /// <summary>The 7 key of the top row.</summary>
    Num7,
    /// <summary>The 8 key of the top row.</summary>
    Num8,
    /// <summary>The 9 key of the top row.</summary>
    Num9,
    /// <summary>The 0 key of the top row.</summary>
    Num0,
    /// <summary>Return (Enter).</summary>
    Return = 40,
    /// <summary>Escape.</summary>
    Escape,
    /// <summary>Backspace.</summary>
    Backspace,
    /// <summary>Tab.</summary>
    Tab,
    /// <summary>The space bar.</summary>
    Space,
    /// <summary>The - key.</summary>
    Minus,
    /// <summary>The = key.</summary>
    Equal,
    /// <summary>The [ key.</summary>
    LeftBracket,
    /// <summary>The ] key.</summary>
    RightBracket,
    /// <summary>The \ key.</summary>
    Backslash,
    /// <summary>The ; key.</summary>
    Semicolon = 51,
    /// <summary>The ' key.</summary>
    Apostrophe,
    /// <summary>The ` key (left of 1).</summary>
    Grave,
    /// <summary>The , key.</summary>
    Comma,
    /// <summary>The . key.</summary>
    Period,
    /// <summary>The / key.</summary>
    Slash,
    /// <summary>Caps Lock.</summary>
    CapsLock,
    /// <summary>F1.</summary>
    F1 = 58,
    /// <summary>F2.</summary>
    F2,
    /// <summary>F3.</summary>
    F3,
    /// <summary>F4.</summary>
    F4,
    /// <summary>F5.</summary>
    F5,
    /// <summary>F6.</summary>
    F6,
    /// <summary>F7.</summary>
    F7,
    /// <summary>F8.</summary>
    F8,
    /// <summary>F9.</summary>
    F9,
    /// <summary>F10.</summary>
    F10,
    /// <summary>F11.</summary>
    F11,
    /// <summary>F12.</summary>
    F12,
    /// <summary>Print Screen.</summary>
    PrintScreen = 70,
    /// <summary>Scroll Lock.</summary>
    ScrollLock,
    /// <summary>Pause.</summary>
    Pause,
    /// <summary>Insert.</summary>
    Insert,
    /// <summary>Home.</summary>
    Home,
    /// <summary>Page Up.</summary>
    PageUp,
    /// <summary>Delete.</summary>
    Delete,
    /// <summary>End.</summary>
    End,
    /// <summary>Page Down.</summary>
    PageDown,
    /// <summary>The right arrow.</summary>
    Right = 79,
    /// <summary>The left arrow.</summary>
    Left,
    /// <summary>The down arrow.</summary>
    Down,
    /// <summary>The up arrow.</summary>
    Up,
    /// <summary>Num Lock.</summary>
    NumLock = 83,
    /// <summary>The keypad /.</summary>
    NumpadDivide,
    /// <summary>The keypad *.</summary>
    NumpadMultiply,
    /// <summary>The keypad -.</summary>
    NumpadMinus,
    /// <summary>The keypad +.</summary>
    NumpadPlus,
    /// <summary>The keypad Enter.</summary>
    NumpadEnter,
    /// <summary>Keypad 1.</summary>
    Numpad1 = 89,
    /// <summary>Keypad 2.</summary>
    Numpad2,
    /// <summary>Keypad 3.</summary>
    Numpad3,
    /// <summary>Keypad 4.</summary>
    Numpad4,
    /// <summary>Keypad 5.</summary>
    Numpad5,
    /// <summary>Keypad 6.</summary>
    Numpad6,
    /// <summary>Keypad 7.</summary>
    Numpad7,
    /// <summary>Keypad 8.</summary>
    Numpad8,
    /// <summary>Keypad 9.</summary>
    Numpad9,
    /// <summary>Keypad 0.</summary>
    Numpad0,
    /// <summary>The keypad ..</summary>
    NumpadPeriod,
    /// <summary>The left Ctrl.</summary>
    LeftCtrl = 224,
    /// <summary>The left Shift.</summary>
    LeftShift,
    /// <summary>The left Alt.</summary>
    LeftAlt,
    /// <summary>The left Windows / Command key.</summary>
    LeftGui,
    /// <summary>The right Ctrl.</summary>
    RightCtrl,
    /// <summary>The right Shift.</summary>
    RightShift,
    /// <summary>The right Alt (AltGr).</summary>
    RightAlt,
    /// <summary>The right Windows / Command key.</summary>
    RightGui,
}

/// <summary>The buttons of a gamepad. South is the bottom face button: A on an Xbox pad, Cross on a PlayStation one.</summary>
public enum GamepadButton
{
    /// <summary>No button.</summary>
    None = -1,
    /// <summary>The bottom face button (A on Xbox, Cross on PlayStation).</summary>
    South = 0,
    /// <summary>The right face button (B, Circle).</summary>
    East,
    /// <summary>The left face button (X, Square).</summary>
    West,
    /// <summary>The top face button (Y, Triangle).</summary>
    North,
    /// <summary>Back / Select / Share.</summary>
    Back,
    /// <summary>The home button (Xbox, PS).</summary>
    Guide,
    /// <summary>Start / Menu / Options.</summary>
    Start,
    /// <summary>Pressing the left stick in.</summary>
    LeftStick,
    /// <summary>Pressing the right stick in.</summary>
    RightStick,
    /// <summary>The left shoulder button (LB, L1).</summary>
    LeftShoulder,
    /// <summary>The right shoulder button (RB, R1).</summary>
    RightShoulder,
    /// <summary>D-pad up.</summary>
    DpadUp,
    /// <summary>D-pad down.</summary>
    DpadDown,
    /// <summary>D-pad left.</summary>
    DpadLeft,
    /// <summary>D-pad right.</summary>
    DpadRight,
}

/// <summary>The buttons of a mouse, for <see cref="Input.MouseState"/> (the old <c>MOUSE_LEFT</c> ...).</summary>
public enum MouseButton
{
    /// <summary>The left button.</summary>
    Left = 0,
    /// <summary>The right button.</summary>
    Right = 1,
    /// <summary>The middle button (pressing the wheel).</summary>
    Middle = 2,
    /// <summary>The first side button (usually "back").</summary>
    X1 = 3,
    /// <summary>The second side button (usually "forward").</summary>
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
/// <example>
/// <code>
/// if (Input.KeyState(Key.F5) == KeyState.Push) Console.WriteLine("F5");   // not recorded in a replay
/// Input.Bind(VirtualKey.Shot, Key.Z, GamepadButton.South);
/// </code>
/// </example>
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
