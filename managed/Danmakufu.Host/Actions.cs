namespace Danmakufu.Host;

/// <summary>
/// An input action: something the player does (shoot, bomb, focus, move), by name instead of by key. A replay records the keys behind
/// the actions, so actions replay too.
/// <code>
/// if (Actions.Shot.IsDown) ...        // pressed this frame, or held
/// if (Actions.Bomb.IsPressed) ...     // pressed this frame
/// </code>
/// The menu keys (ok, cancel, pause and the four directions) are actions too; <see cref="Input.VirtualKeyState"/> reads a virtual
/// key itself.
/// </summary>
public sealed class InputAction(string name, VirtualKey key)
{
    /// <summary>The action's name ("shot", "focus" ...): the one sprite animations read as <c>key.&lt;name&gt;</c>.</summary>
    public string Name { get; } = name;

    /// <summary>The virtual key behind the action. A game may point it at another one (one of its own, made with <see cref="Input.Bind"/>).</summary>
    public VirtualKey Key { get; set; } = key;

    /// <summary>The state of the key this frame.</summary>
    public KeyState State => (KeyState)Stg_Input_GetVirtualKeyState((int)Key);

    /// <summary>Pressed this frame, or held.</summary>
    public bool IsDown => State is KeyState.Push or KeyState.Hold;

    /// <summary>Pressed this frame (not held from before).</summary>
    public bool IsPressed => State == KeyState.Push;

    /// <summary>Held from an earlier frame (not pressed just now).</summary>
    public bool IsHeld => State == KeyState.Hold;

    /// <summary>Let go this frame.</summary>
    public bool IsReleased => State == KeyState.Pull;

    /// <summary>Not pressed, and not let go just now either.</summary>
    public bool IsFree => State == KeyState.Free;

    public override string ToString() => $"{Name} ({Key})";
}

/// <summary>The actions of a game: shoot, bomb, focus, the four directions, and the menu keys.</summary>
public static class Actions
{
    public static InputAction Shot { get; } = new("shot", VirtualKey.Shot);
    public static InputAction Bomb { get; } = new("bomb", VirtualKey.Bomb);
    public static InputAction Focus { get; } = new("focus", VirtualKey.SlowMove);
    public static InputAction Left { get; } = new("left", VirtualKey.Left);
    public static InputAction Right { get; } = new("right", VirtualKey.Right);
    public static InputAction Up { get; } = new("up", VirtualKey.Up);
    public static InputAction Down { get; } = new("down", VirtualKey.Down);
    public static InputAction Ok { get; } = new("ok", VirtualKey.Ok);
    public static InputAction Cancel { get; } = new("cancel", VirtualKey.Cancel);
    public static InputAction Pause { get; } = new("pause", VirtualKey.Pause);
}
