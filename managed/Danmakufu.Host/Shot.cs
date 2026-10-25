using System.Runtime.InteropServices;

namespace Danmakufu.Host;

public enum ShotOwner
{
    Player = 0,
    Enemy = 1,
    /// <summary>Both owners at once - only valid for <see cref="Shot.DeleteInCircle"/>, not shot creation.</summary>
    Both = 2,
}

/// <summary>Mirrors StgShotManager::DEL_TYPE_* (Common/StgShot.hpp).</summary>
public enum ShotDeleteType
{
    All = 0,
    ShotOnly = 1, // Keeps lasers
    Child = 2,
}

/// <summary>Mirrors StgShotManager::TO_TYPE_* (Common/StgShot.hpp).</summary>
public enum ShotDeleteEffect
{
    Immediate = 0,
    Fade = 1,
    ConvertToItem = 2,
}

/// <summary>
/// A single STG bullet, created and driven by the native, VM-free StgHarness (Common/
/// StgHarness.hpp) - deliberately NOT a <see cref="DanmakufuObject"/>, since it lives in an
/// entirely separate native handle space (StgHarness's own StgStageScriptObjectManager/
/// StgShotManager, not ScriptObjectRegistry/GcLib/DxScriptInterop.hpp). Movement (via the shot's
/// own move pattern), rendering, auto-delete-off-screen, and collision registration all happen
/// natively once created - nothing here needs to be called every frame to keep a shot alive or
/// moving; the StgHarness itself is ticked once per frame from the native Application::loop().
/// </summary>
public sealed partial class Shot : StgObject
{
    private Shot(int handle) : base(handle) { }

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

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreatePlayerShotA1(float x, float y, double speed, double angle, double damage, double life, int idShot);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Stg_LoadEnemyShotData(string path);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Stg_LoadPlayerShotData(string path);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateShotA1(
        float x, float y, float speed, float angle, int idShot, int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateShotA2(
        float x, float y, float speed, float angle, float accel, float maxSpeed, float angularVelocity, int idShot,
        int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateShotB1(
        float x, float y, float speedX, float speedY, int idShot, int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateLooseLaserA1(
        float x, float y, float speed, float angle, int length, int width, int idShot, int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateStraightLaserA1(
        float x, float y, float angle, int length, int width, int deleteFrame, int idShot, int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateCurveLaserA1(
        float x, float y, float speed, float angle, int length, int width, int idShot, int delay, int ownerType
    );

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_GetShotCountAll();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_DeleteShotInCircle(
        int typeDelete, int typeTo, int ownerType, float cx, float cy, float radius, int hasRadius
    );
}
