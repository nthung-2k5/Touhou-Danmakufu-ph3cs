using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Stage-wide queries: the playfield rectangle and the replay-safe random generator.</summary>
public static partial class Stage
{
    /// <summary>The STG frame (the playfield) in screen pixels.</summary>
    public static RectF Frame
    {
        get
        {
            Span<int> r = stackalloc int[4];
            unsafe
            {
                fixed (int* p = r) Stg_GetStgFrame(p);
            }
            return RectF.FromLTRB(r[0], r[1], r[2], r[3]);
        }
        set => Stg_SetStgFrame((int)value.X, (int)value.Y, (int)(value.X + value.Width), (int)(value.Y + value.Height));
    }

    public static float FrameWidth => Frame.Width;
    public static float FrameHeight => Frame.Height;

    /// <summary>The score counter (GetScore / AddScore).</summary>
    public static long Score
    {
        get => Stg_Info_GetScore();
        set => Stg_Info_SetScore(value);
    }

    public static void AddScore(long delta) => Stg_Info_AddScore(delta);

    public static long Graze
    {
        get => Stg_Info_GetGraze();
        set => Stg_Info_SetGraze(value);
    }

    public static void AddGraze(long delta) => Stg_Info_AddGraze(delta);

    public static long Point
    {
        get => Stg_Info_GetPoint();
        set => Stg_Info_SetPoint(value);
    }

    public static void AddPoint(long delta) => Stg_Info_AddPoint(delta);

    /// <summary>A real number in [min, max] from the stage's random generator - use this (not <see cref="Random"/>) so replays stay deterministic.</summary>
    public static double Rand(double min, double max) => Stg_Rand(min, max);

    /// <summary>An integer in [min, max] (inclusive) from the stage's random generator.</summary>
    public static int RandInt(int min, int max) => Stg_RandInt(min, max);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static unsafe partial void Stg_GetStgFrame(int* out4);

    /// <summary>The position of the enemy hit area closest to (x, y) - GetEnemyIntersectionPosition(x, y, 1) - or null if there is none.</summary>
    public static (float X, float Y)? NearestEnemyPosition(float x, float y)
    {
        Span<float> position = stackalloc float[2];
        unsafe
        {
            fixed (float* p = position)
            {
                if (Stg_GetEnemyIntersectionPosition(x, y, p) == 0) return null;
            }
        }
        return (position[0], position[1]);
    }

    /// <summary>Shifts everything inside the playfield by (x, y) pixels - the bomb's screen shake. (0, 0) puts it back.</summary>
    public static void Shake(float x, float y) => Stg_SetWorldShake(x, y);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static unsafe partial int Stg_GetEnemyIntersectionPosition(float x, float y, float* out2);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_SetWorldShake(float x, float y);

    /// <summary>The seed of the stage's random generator; setting it restarts the sequence (what a replay restores).</summary>
    public static uint RandSeed
    {
        get => Stg_Rand_GetSeed();
        set => Stg_Rand_SetSeed(value);
    }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial uint Stg_Rand_GetSeed();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Rand_SetSeed(uint seed);

    /// <summary>Removes everything the stage created and restarts the stage machinery - between stages of a package script.</summary>
    internal static void Reset() => Stg_ResetStage();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_ResetStage();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_SetStgFrame(int left, int top, int right, int bottom);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Rand(double min, double max);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial long Stg_Info_GetScore();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_SetScore(long value);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_AddScore(long delta);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial long Stg_Info_GetGraze();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_SetGraze(long value);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_AddGraze(long delta);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial long Stg_Info_GetPoint();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_SetPoint(long value);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Info_AddPoint(long delta);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_RandInt(int min, int max);
}

/// <summary>The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their math.</summary>
public static class Deg
{
    private const double ToRad = Math.PI / 180.0;
    private const double ToDeg = 180.0 / Math.PI;

    public static double Sin(double degrees) => Math.Sin(degrees * ToRad);
    public static double Cos(double degrees) => Math.Cos(degrees * ToRad);
    public static double Tan(double degrees) => Math.Tan(degrees * ToRad);
    public static double Atan2(double y, double x) => Math.Atan2(y, x) * ToDeg;
    public static double Asin(double v) => Math.Asin(v) * ToDeg;
    public static double Acos(double v) => Math.Acos(v) * ToDeg;
    public static double ToRadians(double degrees) => degrees * ToRad;
}
