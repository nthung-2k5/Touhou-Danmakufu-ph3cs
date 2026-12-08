using System.Runtime.InteropServices;

namespace Danmakufu.Host;

public enum ShotOwner
{
    Player = 0,
    Enemy = 1,
    /// <summary>Both owners at once - only valid for <see cref="Shot.DeleteInCircle"/>, not shot creation.</summary>
    Both = 2,
}

/// <summary>Mirrors StgShotManager::DEL_TYPE_* (Stg/StgShot.hpp).</summary>
public enum ShotDeleteType
{
    All = 0,
    ShotOnly = 1, // Keeps lasers
    Child = 2,
}

/// <summary>
/// What GetShotDataInfoA1 tells about a graphic of a shot sheet: the first frame's source rectangle (left, top, right, bottom), its
/// blend modes, alpha, delay colour and delay graphic, how many frames it has, whether its angle is fixed, its spin range (degrees per
/// frame) and its hit circles.
/// </summary>
public sealed record ShotDataInfo(
    (int Left, int Top, int Right, int Bottom) SourceRect,
    BlendMode Blend,
    BlendMode DelayBlend,
    int Alpha,
    Rgba DelayColor,
    int DelayGraphic,
    int FrameCount,
    bool FixedAngle,
    double AngularVelocityMin,
    double AngularVelocityMax,
    (float X, float Y, float Radius)[] HitCircles);

/// <summary>Mirrors StgShotManager::TO_TYPE_* (Stg/StgShot.hpp).</summary>
public enum ShotDeleteEffect
{
    Immediate = 0,
    Fade = 1,
    ConvertToItem = 2,
}

/// <summary>
/// A single STG bullet, created and driven by the native stage (Stg/StgHarness.hpp) -
/// deliberately NOT a <see cref="DanmakufuObject"/>, since it lives in an entirely separate
/// native handle space (the stage's own StgObjectManager/StgShotManager, not
/// ScriptObjectRegistry/Scripting/Interop/DxScriptInterop.hpp). Movement (via the shot's
/// own move pattern), rendering, auto-delete-off-screen, and collision registration all happen
/// natively once created - nothing here needs to be called every frame to keep a shot alive or
/// moving; the stage itself is ticked once per frame from the native Application::loop().
/// </summary>
public sealed partial class Shot : StgObject
{
    private Shot(int handle) : base(handle) { }

    /// <summary>
    /// SetShotDeleteEventEnable: whether shots that disappear in this way raise their stage event (Events.ShotDeleted). All are on at the
    /// start.
    /// </summary>
    public static void SetDeleteEvent(ShotDeleteEffect effect, bool enable) => Stg_SetShotDeleteEventEnable((int)effect, enable ? 1 : 0);

    /// <summary>SetShotTextureFilter: how every shot picture is sampled (Linear and Linear at the start).</summary>
    public static void SetTextureFilter(TextureFilter min, TextureFilter mag) => Stg_SetShotTextureFilter((int)min, (int)mag);

    /// <summary>
    /// GetShotDataInfoA1: what the shot sheet says about a graphic (the enemy sheet, or the player's with <paramref name="player"/>),
    /// or null if there is no such graphic.
    /// </summary>
    public static unsafe ShotDataInfo? DataInfo(int graphic, bool player = false)
    {
        double* v = stackalloc double[14];
        int who = player ? 1 : 0;
        if (Stg_GetShotDataInfo(graphic, who, v) == 0) return null;

        var flat = new float[64 * 3];
        int found;
        fixed (float* p = flat) found = Stg_GetShotDataCircles(graphic, who, p, 64);
        var circles = new (float X, float Y, float Radius)[Math.Max(found, 0)];
        for (int i = 0; i < circles.Length; i++) circles[i] = (flat[3 * i], flat[3 * i + 1], flat[3 * i + 2]);

        return new ShotDataInfo(
            ((int)v[0], (int)v[1], (int)v[2], (int)v[3]), (BlendMode)(int)v[4], (BlendMode)(int)v[5], (int)v[6],
            Rgba.FromArgb((uint)v[7]), (int)v[8], (int)v[9], v[10] != 0, v[11], v[12], circles);
    }

    internal static Shot FromHandle(int handle) => new(handle);

    /// <summary>Loads a shot-data sheet (the classic #ShotData script format) - call at least once before <see cref="CreateA1"/> so a given shotDataId resolves to a real texture/hitbox.</summary>
    public static bool LoadEnemyShotData(string path) => Stg_LoadEnemyShotData(path) != 0;

    public static bool LoadPlayerShotData(string path) => Stg_LoadPlayerShotData(path) != 0;

    /// <summary>Total live shots across both owner types - compare against a self-imposed cap before spawning more (native cap is StgShotManager::SHOT_MAX = 10000).</summary>
    public static int Count => Stg_GetShotCountAll();

    /// <summary>
    /// Bomb/bullet-cancel effect - deletes every matching shot in the given circle (or, with
    /// <paramref name="radius"/> null, the whole delete-clip region). <paramref name="owner"/>
    /// selects which side's bullets to clear (<see cref="ShotOwner.Both"/> for everything).
    /// </summary>
    public static void DeleteInCircle(
        ShotDeleteType type, ShotDeleteEffect effect, ShotOwner owner, float cx, float cy, float? radius = null
    ) => Stg_DeleteShotInCircle(
        (int)type, (int)effect, (int)owner, cx, cy, radius ?? 0f, radius.HasValue ? 1 : 0
    );

    /// <summary>
    /// Spawns a bullet at (x, y) moving at <paramref name="speed"/> px/frame toward
    /// <paramref name="angleDegrees"/> (0 = +X, increasing clockwise - the original Danmakufu
    /// convention). Returns null if the native shot cap was hit or no stage is active yet.
    /// </summary>
    public static Shot? CreateA1(
        float x, float y, float speed, float angleDegrees, int shotDataId, int delay, ShotOwner owner = ShotOwner.Enemy
    )
    {
        int handle = Stg_CreateShotA1(x, y, speed, angleDegrees, shotDataId, delay, (int)owner);
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>CreatePlayerShotA1: a player shot with damage and penetration (how many hits it survives), using the sheet loaded by <see cref="LoadPlayerShotData"/>.</summary>
    public static Shot? CreatePlayerShot(float x, float y, double speed, double angleDegrees, double damage, double penetration, int shotDataId)
    {
        int handle = Stg_CreatePlayerShotA1(x, y, speed, angleDegrees, damage, penetration, shotDataId);
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>The old CreateShotA2: <see cref="CreateA1"/> plus a constant acceleration (px/frame^2, capped at <paramref name="maxSpeed"/>).</summary>
    public static Shot? CreateA2(
        float x, float y, float speed, float angleDegrees, float accel, float maxSpeed, int shotDataId, int delay,
        ShotOwner owner = ShotOwner.Enemy) =>
        CreateA2(x, y, speed, angleDegrees, accel, maxSpeed, 0f, shotDataId, delay, owner);

    /// <summary>Same as <see cref="CreateA1"/>, plus a constant acceleration (px/frame^2, capped at maxSpeed) and angular velocity (degrees/frame, added to the travel angle every frame).</summary>
    public static Shot? CreateA2(
        float x, float y, float speed, float angleDegrees, float accel, float maxSpeed, float angularVelocityDegrees,
        int shotDataId, int delay, ShotOwner owner = ShotOwner.Enemy
    )
    {
        int handle = Stg_CreateShotA2(
            x, y, speed, angleDegrees, accel, maxSpeed, angularVelocityDegrees, shotDataId, delay, (int)owner
        );
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>Velocity given directly as (speedX, speedY) px/frame instead of speed+angle - for shots that don't need an angle-based move pattern.</summary>
    public static Shot? CreateB1(float x, float y, float speedX, float speedY, int shotDataId, int delay, ShotOwner owner = ShotOwner.Enemy)
    {
        int handle = Stg_CreateShotB1(x, y, speedX, speedY, shotDataId, delay, (int)owner);
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>A "conveyor belt" laser: grows from a fixed origin point as it travels, tail lagging behind the head.</summary>
    public static Shot? CreateLooseLaser(
        float x, float y, float speed, float angleDegrees, int length, int width, int shotDataId, int delay,
        ShotOwner owner = ShotOwner.Enemy
    )
    {
        int handle = Stg_CreateLooseLaserA1(x, y, speed, angleDegrees, length, width, shotDataId, delay, (int)owner);
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>A "telegraphed beam" laser: a fixed-direction ray that appears after <paramref name="delay"/> frames and auto-deletes after <paramref name="deleteFrame"/> frames (0 = never).</summary>
    public static Shot? CreateStraightLaser(
        float x, float y, float angleDegrees, int length, int width, int deleteFrame, int shotDataId, int delay,
        ShotOwner owner = ShotOwner.Enemy
    )
    {
        int handle = Stg_CreateStraightLaserA1(
            x, y, angleDegrees, length, width, deleteFrame, shotDataId, delay, (int)owner
        );
        return handle < 0 ? null : new Shot(handle);
    }

    /// <summary>A "snake" laser: a trail of connected nodes following the object's own path as it moves.</summary>
    public static Shot? CreateCurveLaser(
        float x, float y, float speed, float angleDegrees, int length, int width, int shotDataId, int delay,
        ShotOwner owner = ShotOwner.Enemy
    )
    {
        int handle = Stg_CreateCurveLaserA1(x, y, speed, angleDegrees, length, width, shotDataId, delay, (int)owner);
        return handle < 0 ? null : new Shot(handle);
    }
}
