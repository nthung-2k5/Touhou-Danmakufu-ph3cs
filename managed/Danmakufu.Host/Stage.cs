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

    /// <summary>
    /// GetEnemyIntersectionPosition(x, y, count): the positions of up to <paramref name="count"/> enemy hit areas, nearest first.
    /// </summary>
    public static unsafe (float X, float Y)[] NearestEnemyPositions(float x, float y, int count)
    {
        if (count <= 0) return [];
        var flat = new float[Math.Min(count, 4096) * 2];
        int found;
        fixed (float* p = flat) found = Stg_GetEnemyIntersectionPositions(x, y, flat.Length / 2, p);

        var positions = new (float, float)[Math.Max(found, 0)];
        for (int i = 0; i < positions.Length; i++) positions[i] = (flat[2 * i], flat[2 * i + 1]);
        return positions;
    }

    /// <summary>GetStageTimeF: the frames the stage has run - one per update, whatever the speed of the game.</summary>
    public static int CurrentFrame => Stg_GetStageFrame();

    /// <summary>Whether the stage is held, as it is while the pause menu is up.</summary>
    public static bool IsPaused => Stg_GetPaused() != 0;

    /// <summary>
    /// StartSlow: until <see cref="StopSlow"/> the stage advances only <paramref name="fps"/> frames in every 60 (1 to 59; anything
    /// else is normal speed). On the others nothing of it moves and no script of it runs. It ends with the stage.
    /// </summary>
    public static void StartSlow(int fps) => StageFramework.SetSlow(fps);

    /// <summary>StopSlow.</summary>
    public static void StopSlow() => StageFramework.SetSlow(SlowMotion.Normal);

    /// <summary>
    /// The draw layers of enemy and player shots, and of items, made from now on (SetShotRenderPriority / SetItemRenderPriority); both
    /// frame names. At first shots are on "bullets" and items on "items".
    /// </summary>
    public static void SetShotDrawLayers(string shots, string items)
    {
        if (Layers.Describe(shots).Space != LayerSpace.Frame || Layers.Describe(items).Space != LayerSpace.Frame)
            throw new ArgumentException("Shots and items are drawn on frame layers.");
        Stg_SetShotRenderPriorities(Layers.Place(shots).Order, Layers.Place(items).Order);
    }

    /// <summary>
    /// SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 by default).
    /// </summary>
    public static void SetShotAutoDeleteClip(int left, int top, int right, int bottom) =>
        Stg_SetShotAutoDeleteClip(left, top, right, bottom);

    /// <summary>
    /// SetDefaultBonusItemEnable: whether a shot cleared into an item makes the engine's own bonus item. Off, make your own in
    /// <see cref="Events.ShotDeleted"/>.
    /// </summary>
    public static void SetDefaultBonusItems(bool enable) => Stg_SetDefaultBonusItemEnable(enable ? 1 : 0);

    /// <summary>How many player shots touched an enemy since the last call; the count starts again.</summary>
    public static int TakePlayerShotHits() => Stg_TakePlayerShotHits();

    /// <summary>Shifts everything inside the playfield by (x, y) pixels - the bomb's screen shake. (0, 0) puts it back.</summary>
    public static void Shake(float x, float y) => Stg_SetWorldShake(x, y);

    /// <summary>The seed of the stage's random generator; setting it restarts the sequence (what a replay restores).</summary>
    public static uint RandSeed
    {
        get => Stg_Rand_GetSeed();
        set => Stg_Rand_SetSeed(value);
    }

    /// <summary>Removes everything the stage created and restarts the stage machinery - between stages of a package script.</summary>
    internal static void Reset() => Stg_ResetStage();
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
