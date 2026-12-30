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
/// <param name="name">Its name (<c>"shot"</c>), for logs and animation rules.</param>
/// <param name="key">The virtual key behind it.</param>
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

    /// <summary>The action's name and its virtual key, for logs.</summary>
    public override string ToString() => $"{Name} ({Key})";
}

/// <summary>The actions of a game: shoot, bomb, focus, the four directions, and the menu keys.</summary>
public static class Actions
{
    /// <summary>Fire (<see cref="VirtualKey.Shot"/>).</summary>
    public static InputAction Shot { get; } = new("shot", VirtualKey.Shot);
    /// <summary>Bomb (<see cref="VirtualKey.Bomb"/>).</summary>
    public static InputAction Bomb { get; } = new("bomb", VirtualKey.Bomb);
    /// <summary>Focus: move slowly (<see cref="VirtualKey.SlowMove"/>).</summary>
    public static InputAction Focus { get; } = new("focus", VirtualKey.SlowMove);
    /// <summary>Move left; also left in menus.</summary>
    public static InputAction Left { get; } = new("left", VirtualKey.Left);
    /// <summary>Move right; also right in menus.</summary>
    public static InputAction Right { get; } = new("right", VirtualKey.Right);
    /// <summary>Move up; also up in menus.</summary>
    public static InputAction Up { get; } = new("up", VirtualKey.Up);
    /// <summary>Move down; also down in menus.</summary>
    public static InputAction Down { get; } = new("down", VirtualKey.Down);
    /// <summary>Confirm in menus (<see cref="VirtualKey.Ok"/>).</summary>
    public static InputAction Ok { get; } = new("ok", VirtualKey.Ok);
    /// <summary>Cancel in menus (<see cref="VirtualKey.Cancel"/>).</summary>
    public static InputAction Cancel { get; } = new("cancel", VirtualKey.Cancel);
    /// <summary>Pause (<see cref="VirtualKey.Pause"/>).</summary>
    public static InputAction Pause { get; } = new("pause", VirtualKey.Pause);
}
