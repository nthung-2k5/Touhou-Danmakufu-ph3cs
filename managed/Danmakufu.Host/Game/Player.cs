using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>What a key or button did this frame (the old <c>KEY_FREE</c>, <c>KEY_PUSH</c>, <c>KEY_PULL</c>, <c>KEY_HOLD</c>).</summary>
public enum KeyState
{
    /// <summary>Up, and it was up last frame too.</summary>
    Free = 0,
    /// <summary>Pressed this frame.</summary>
    Push = 1,
    /// <summary>Let go this frame.</summary>
    Pull = 2,
    /// <summary>Down since an earlier frame.</summary>
    Hold = 3,
}

/// <summary>
/// The buttons of the game (the old <c>VK_*</c>), each bound to a keyboard key and a gamepad button. The stage's keys are recorded in
/// replays. Most scripts read them through <see cref="Actions"/>; <see cref="Input.VirtualKeyState"/> reads one directly.
/// </summary>
public enum VirtualKey
{
    /// <summary>Move left (<c>VK_LEFT</c>).</summary>
    Left = 0,
    /// <summary>Move right (<c>VK_RIGHT</c>).</summary>
    Right = 1,
    /// <summary>Move up (<c>VK_UP</c>).</summary>
    Up = 2,
    /// <summary>Move down (<c>VK_DOWN</c>).</summary>
    Down = 3,
    /// <summary>Confirm in menus (<c>VK_OK</c>).</summary>
    Ok = 4,
    /// <summary>Cancel in menus (<c>VK_CANCEL</c>).</summary>
    Cancel = 5,
    /// <summary>Fire (<c>VK_SHOT</c>).</summary>
    Shot = 6,
    /// <summary>Bomb (<c>VK_BOMB</c>).</summary>
    Bomb = 7,
    /// <summary>Focus: move slowly and show the hitbox (<c>VK_SLOWMOVE</c>).</summary>
    SlowMove = 8,
    /// <summary>A spare button for the game's own use (<c>VK_USER1</c>).</summary>
    User1 = 9,
    /// <summary>A second spare button (<c>VK_USER2</c>).</summary>
    User2 = 10,
    /// <summary>Pause (<c>VK_PAUSE</c>).</summary>
    Pause = 11,

    /// <summary>Where the numbers of keys a stage makes up start (<see cref="Input.Bind"/>).</summary>
    FirstStageKey = 256,

    /// <summary>Where the numbers of keys a player script makes up start.</summary>
    FirstPlayerKey = 512,
}

/// <summary>Where the player is between being hit and coming back (<see cref="Player.State"/>, the old <c>STATE_*</c>).</summary>
public enum PlayerState
{
    /// <summary>In play (<c>STATE_NORMAL</c>).</summary>
    Normal = 0,
    /// <summary>Just hit: the deathbomb window is open, and a bomb now still saves the player (<c>STATE_HIT</c>).</summary>
    Hit = 1,
    /// <summary>Shot down, waiting to come back (<c>STATE_DOWN</c>).</summary>
    Down = 2,
    /// <summary>Out of lives: the stage is over for the player (<c>STATE_END</c>).</summary>
    End = 3,
}

/// <summary>
/// The stage's one player object (the old <c>ObjPlayer_*</c> and <c>GetPlayer*</c> functions). It is a stage object like
/// <see cref="Shot"/>, not a <see cref="DanmakufuObject"/>. It moves by itself with the arrow keys, slowly while
/// <see cref="VirtualKey.SlowMove"/> is held; firing and bombing are the player script's: read <see cref="Actions.Shot"/> and
/// <see cref="Actions.Bomb"/> and make shots with <see cref="Shot.CreatePlayerShot"/> (or a <see cref="BurstFire"/>).
/// </summary>
/// <example>
/// <code>
/// if (Player.Current is { } player)
/// {
///     player.SetInvincibilityFrame(180);
///     player.Spell += 1;
///     if (player.State == PlayerState.Normal) Shot.FireOne(player.X, 0, DS.BALL_M_RED, Motion.Linear(2, 90));
/// }
/// </code>
/// </example>
public sealed partial class Player : StgSpriteObject
{
    private Player(int handle) : base(handle) { }

    /// <summary>Creates the stage's player object. There is only ever one meaningful player per stage - calling this again creates a second, independently-moving object sharing the same input, which is almost never what you want.</summary>
    public static Player Create() => new(Stg_CreatePlayer());

    /// <summary>Lives left (GetPlayerLife / SetPlayerLife). A hit with no lives left ends the stage for the player.</summary>
    public double Life
    {
        get => Stg_Player_GetLife(Handle);
        set => Stg_Player_SetLife(Handle, value);
    }

    /// <summary>Bombs left (GetPlayerSpell / SetPlayerSpell).</summary>
    public double Spell
    {
        get => Stg_Player_GetSpell(Handle);
        set => Stg_Player_SetSpell(Handle, value);
    }

    /// <summary>The player's power (GetPlayerPower / SetPlayerPower); what it does is up to the player script.</summary>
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

    /// <summary>Where the player is between a hit and coming back (GetPlayerState).</summary>
    public PlayerState State => (PlayerState)Stg_Player_GetState(Handle);

    /// <summary>SetPlayerInvincibilityFrame: makes the player invincible for <paramref name="frame"/> frames from now.</summary>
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

    /// <summary>
    /// IsPermitPlayerSpell: whether the player may bomb right now (not forbidden, and in play or within the deathbomb window). It does
    /// not look at the stock (<see cref="Spell"/>) or at a bomb that is going on (<see cref="IsBombActive"/>).
    /// </summary>
    public bool CanBomb => Stg_Player_IsPermitSpell(Handle) != 0;

    /// <summary>
    /// Calls a bomb as if the bomb key had been pressed: uses up one from the stock and starts the spell (<c>PlayerSpell</c> event).
    /// False when it cannot be called now: bombing is forbidden (<see cref="CanBomb"/>), the player is not in play, a bomb is already
    /// active, or there is none left.
    /// </summary>
    public bool CallBomb() => Stg_Player_CallSpell(Handle) != 0;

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
