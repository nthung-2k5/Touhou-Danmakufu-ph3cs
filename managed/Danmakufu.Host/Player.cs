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

/// <summary>Mirrors Core/Types.hpp's VirtualKey (the subset the stage maps - see StgStageController's constructor, Common/StgStageController.cpp).</summary>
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

    /// <summary>Where the numbers of keys a stage makes up start (<see cref="Input.Bind"/>).</summary>
    FirstStageKey = 256,

    /// <summary>Where the numbers of keys a player script makes up start.</summary>
    FirstPlayerKey = 512,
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
/// The stage's one player object, created and driven by the native stage (Common/StgHarness.hpp) -
/// like <see cref="Shot"/>, deliberately NOT a <see cref="DanmakufuObject"/> (a separate native
/// handle space: the stage's own StgObjectManager, not ScriptObjectRegistry). Movement (arrow keys + slow-move via <see cref="VirtualKey.SlowMove"/>)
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

    /// <summary>The bomb is over; the next one may start.</summary>
    public void EndSpell() => Stg_Player_EndSpell(Handle);

    // ---- movement ----

    /// <summary>SetPlayerSpeed / GetPlayerSpeed: how fast the player walks, and how fast with the slow key held.</summary>
    public (double Fast, double Slow) WalkSpeed
    {
        get => (Stg_Player_GetSpeed(Handle, 0), Stg_Player_GetSpeed(Handle, 1));
        set => Stg_Player_SetSpeed(Handle, value.Fast, value.Slow);
    }

    /// <summary>SetPlayerClip / GetPlayerClip: the rectangle (playfield coordinates, whole pixels) the player stays inside.</summary>
    public RectF MovementArea
    {
        get => RectF.FromLTRB(
            Stg_Player_GetClip(Handle, 0), Stg_Player_GetClip(Handle, 1), Stg_Player_GetClip(Handle, 2), Stg_Player_GetClip(Handle, 3));
        set => Stg_Player_SetClip(
            Handle, (int)value.X, (int)value.Y, (int)(value.X + value.Width), (int)(value.Y + value.Height));
    }

    // ---- shooting and bombing ----

    /// <summary>IsPermitPlayerShot: whether the player may shoot right now (not forbidden, and in play).</summary>
    public bool CanShoot => Stg_Player_IsPermitShot(Handle) != 0;

    /// <summary>IsPermitPlayerSpell: whether the player may bomb right now.</summary>
    public bool CanBomb => Stg_Player_IsPermitSpell(Handle) != 0;

    /// <summary>IsPlayerSpellActive: a bomb is going on.</summary>
    public bool IsBombActive => Stg_Player_IsSpellActive(Handle) != 0;

    /// <summary>IsPlayerLastSpellWait: the player has been hit and a bomb may still save them.</summary>
    public bool IsWaitingForLastBomb => Stg_Player_IsWaitLastSpell(Handle) != 0;

    /// <summary>SetForbidPlayerShot.</summary>
    public void SetShotForbidden(bool forbidden) => Stg_Player_SetForbidShot(Handle, forbidden ? 1 : 0);

    /// <summary>SetForbidPlayerSpell.</summary>
    public void SetBombForbidden(bool forbidden) => Stg_Player_SetForbidSpell(Handle, forbidden ? 1 : 0);

    // ---- being hit ----

    /// <summary>KillPlayer: the player is hit (by nothing in particular). Invincibility protects as usual.</summary>
    public void Kill() => Stg_Player_Kill(Handle);

    /// <summary>ObjPlayer_ClearIntersection: removes the hit and graze circles, ready for new ones.</summary>
    public void ClearIntersectionCircles() => Stg_Player_ClearIntersection(Handle);

    /// <summary>SetPlayerRebirthFrame: how many frames the deathbomb window lasts after a hit.</summary>
    public void SetDeathbombFrames(int frames) => Stg_Player_SetRebirthFrame(Handle, frames);

    /// <summary>SetPlayerRebirthLossFrame: frames of the deathbomb window lost for every hit.</summary>
    public void SetDeathbombLoss(int frames) => Stg_Player_SetRebirthLossFrame(Handle, frames);

    /// <summary>SetPlayerDownStateFrame: the frames the player stays down after losing a life.</summary>
    public void SetDownFrames(int frames) => Stg_Player_SetDownStateFrame(Handle, frames);

    /// <summary>SetPlayerRebirthPosition: where the player comes back.</summary>
    public void SetRebirthPosition(double x, double y) => Stg_Player_SetRebirthPosition(Handle, x, y);

    /// <summary>SetPlayerIntersectionEraseShot: whether a hit clears the shot that did it.</summary>
    public void SetEraseShotOnHit(bool enable) => Stg_Player_SetEraseShotOnHit(Handle, enable ? 1 : 0);

    /// <summary>SetPlayerStateEndEnable: whether running out of lives takes the player to <see cref="PlayerState.End"/>.</summary>
    public void SetEndStateEnabled(bool enable) => Stg_Player_SetStateEndEnable(Handle, enable ? 1 : 0);

    /// <summary>SetPlayerShootdownEventEnable: off, a hit that is not bombed away costs a life but nothing else happens.</summary>
    public void SetShootdownEnabled(bool enable) => Stg_Player_SetShootdownEventEnable(Handle, enable ? 1 : 0);

    /// <summary>SetPlayerInvincibleGraze: whether the player still grazes while invincible.</summary>
    public void SetGrazeWhileInvincible(bool enable) => Stg_Player_SetInvincibleGraze(Handle, enable ? 1 : 0);

    // ---- items ----

    /// <summary>
    /// SetPlayerAutoItemCollectY / GetPlayerAutoItemCollectLine: items fly to the player while it is at this height or above.
    /// A very low value (-10000) turns it off.
    /// </summary>
    public int ItemCollectLine
    {
        get => Stg_Player_GetItemCollectY(Handle);
        set => Stg_Player_SetItemCollectY(Handle, value);
    }

    /// <summary>SetPlayerItemScope: the radius within which the player picks items up.</summary>
    public void SetItemPickupRadius(double radius) => Stg_Player_SetItemScope(Handle, radius);
}
