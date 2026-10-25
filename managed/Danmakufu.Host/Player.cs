using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors Core/Types.hpp's KeyState.</summary>
public enum KeyState
{
    Free = 0,
    Push = 1,
    Pull = 2,
    Hold = 3,
}

/// <summary>Mirrors Core/Types.hpp's VirtualKey (the subset StgHarness actually maps - see StgSystemController::_ResetSystem, Common/StgSystem.cpp).</summary>
public enum VirtualKey
{
    Left = 0,
    Right = 1,
    Up = 2,
    Down = 3,
    Ok = 4,
    Cancel = 5,
    Shot = 6,
    Bomb = 7,
    SlowMove = 8,
    User1 = 9,
    User2 = 10,
    Pause = 11,
}

/// <summary>Mirrors StgPlayerObject::STATE_* (Common/StgPlayer.hpp).</summary>
public enum PlayerState
{
    Normal = 0,
    Hit = 1,
    Down = 2,
    End = 3,
}

/// <summary>
/// The stage's one player object, created and driven by the native, VM-free StgHarness (Common/
/// StgHarness.hpp) - like <see cref="Shot"/>, deliberately NOT a <see cref="DanmakufuObject"/>
/// (a separate native handle space: StgHarness's own StgStageScriptObjectManager, not
/// ScriptObjectRegistry). Movement (arrow keys + slow-move via <see cref="VirtualKey.SlowMove"/>)
/// happens automatically every frame once created - StgPlayerObject reads keyboard state
/// directly, no per-frame call needed here. Firing/bombing is left entirely to the script: poll
/// <see cref="GetKeyState"/> for <see cref="VirtualKey.Shot"/>/<see cref="VirtualKey.Bomb"/> and
/// call <see cref="Shot.CreateA1"/> yourself, matching how a real player script would.
/// </summary>
public sealed partial class Player : StgObject
{
    private Player(int handle) : base(handle) { }

    /// <summary>Creates the stage's player object. There is only ever one meaningful player per stage - calling this again creates a second, independently-moving object sharing the same input, which is almost never what you want.</summary>
    public static Player Create() => new(Stg_CreatePlayer());

    /// <summary>Raw virtual-key state - lets a script implement its own shot-firing/spell-timing logic instead of relying on built-in behavior.</summary>
    public static KeyState GetKeyState(VirtualKey key) => (KeyState)Stg_Input_GetVirtualKeyState((int)key);


    public double Life
    {
        get => Stg_Player_GetLife(Handle);
        set => Stg_Player_SetLife(Handle, value);
    }

    public double Spell
    {
        get => Stg_Player_GetSpell(Handle);
        set => Stg_Player_SetSpell(Handle, value);
    }

    public double Power
    {
        get => Stg_Player_GetPower(Handle);
        set => Stg_Player_SetPower(Handle, value);
    }

    /// <summary>The stage's player object, or null while none has been created.</summary>
    public static Player? Current
    {
        get
        {
            int handle = Stg_GetPlayerObjectID();
            return handle < 0 ? null : new Player(handle);
        }
    }

    /// <summary>ObjPlayer_AddIntersectionCircleA1: the hit circle plus the graze ring around it (graze radius = hit + graze, as in the original).</summary>
    public void AddIntersectionCircle(float offsetX, float offsetY, float hitRadius, float grazeRadius) =>
        Stg_Player_AddIntersectionCircle(Handle, offsetX, offsetY, hitRadius, grazeRadius);

    public PlayerState State => (PlayerState)Stg_Player_GetState(Handle);

    public void SetInvincibilityFrame(int frame) => Stg_Player_SetInvincibilityFrame(Handle, frame);

    /// <summary>Frames of invincibility left (GetPlayerInvincibilityFrame).</summary>
    public int InvincibilityFrame => Stg_Player_GetInvincibilityFrame(Handle);

    /// <summary>
    /// True once after the Bomb key made the player use a bomb: the stock is already reduced and a deathbomb (Bomb pressed in
    /// the moment after being hit) already honoured. The caller performs the bomb and calls <see cref="EndSpell"/> when it is over.
    /// </summary>
    public bool ConsumeSpellRequest() => Stg_Player_ConsumeSpellRequest(Handle) != 0;

    /// <summary>The bomb is over; the next one may start.</summary>
    public void EndSpell() => Stg_Player_EndSpell(Handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreatePlayer();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_GetPlayerObjectID();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_AddIntersectionCircle(int handle, float offsetX, float offsetY, float hitRadius, float grazeRadius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Player_GetLife(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_SetLife(int handle, double life);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Player_GetSpell(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_SetSpell(int handle, double spell);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Player_GetPower(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_SetPower(int handle, double power);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Player_GetState(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_SetInvincibilityFrame(int handle, int frame);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Player_GetInvincibilityFrame(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Player_ConsumeSpellRequest(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Player_EndSpell(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Input_GetVirtualKeyState(int key);
}
