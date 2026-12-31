using System.Runtime.InteropServices;

namespace Danmakufu;

/// <summary>Stage-wide queries: the playfield rectangle and the replay-safe random generator.</summary>
/// <example>
/// <code>
/// Stage.Shake(4, 4);
/// Stage.AddScore(1000);
/// double angle = Stage.Rand(0, 360);   // the only random numbers a replay repeats
/// Stage.StartSlow(30);                 // half speed
/// yield return Wait.Frames(60);
/// Stage.StopSlow();
/// </code>
/// </example>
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

    /// <summary>The stage frame's width in pixels (GetStgFrameWidth; 384 by default).</summary>
    public static float FrameWidth => Frame.Width;
    /// <summary>The stage frame's height in pixels (GetStgFrameHeight; 448 by default).</summary>
    public static float FrameHeight => Frame.Height;

    /// <summary>The score counter (GetScore / AddScore).</summary>
    public static long Score
    {
        get => Stg_Info_GetScore();
        set => Stg_Info_SetScore(value);
    }

    /// <summary>AddScore: adds to the score.</summary>
    public static void AddScore(long delta) => Stg_Info_AddScore(delta);

    /// <summary>GetGraze / SetGraze: how many shots the player grazed this stage.</summary>
    public static long Graze
    {
        get => Stg_Info_GetGraze();
        set => Stg_Info_SetGraze(value);
    }

    /// <summary>AddGraze: adds to the graze count.</summary>
    public static void AddGraze(long delta) => Stg_Info_AddGraze(delta);

    /// <summary>GetPoint / SetPoint: the point items collected this stage.</summary>
    public static long Point
    {
        get => Stg_Info_GetPoint();
        set => Stg_Info_SetPoint(value);
    }

    /// <summary>AddPoint: adds to the point count.</summary>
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
    /// else is normal speed). On the others nothing of it moves and no script of it runs. It ends with the stage; one that is
    /// continued goes on at normal speed. Nothing outside a stage.
    /// </summary>
    public static void StartSlow(int fps) => StageRun.Active?.SetSlow(fps);

    /// <summary>StopSlow.</summary>
    public static void StopSlow() => StageRun.Active?.SetSlow(60);

    /// <summary>
    /// How many frames the stage keeps running after the player has lost the last life (default 0: it ends at once and the stage
    /// script's tasks are cut). With a delay the script goes on, and can call <c>CloseStage</c> itself when it has shown what it wants to.
    /// Set from the stage script; 0 outside a stage.
    /// </summary>
    public static int GameOverDelay
    {
        get => StageRun.Active?.GameOverDelay ?? 0;
        set
        {
            if (StageRun.Active is { } run) run.GameOverDelay = Math.Max(value, 0);
        }
    }

    /// <summary>
    /// The draw layers of enemy and player shots, and of items, made from now on (SetShotRenderPriority / SetItemRenderPriority); both
    /// frame names. At first shots are on "bullets" and items on "items".
    /// </summary>
    /// <exception cref="ArgumentException">A name is not defined, or is not a frame layer.</exception>
    public static void SetShotDrawLayers(string shots, string items)
    {
        if (Layers.Describe(shots).Space != LayerSpace.Frame || Layers.Describe(items).Space != LayerSpace.Frame)
            throw new ArgumentException("Shots and items are drawn on frame layers.");
        Stg_SetShotRenderPriorities(Layers.Place(shots).Id, Layers.Place(items).Id);
    }

    /// <summary>
    /// SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 by default).
    /// </summary>
    public static void SetShotAutoDeleteClip(int left, int top, int right, int bottom) =>
        Stg_SetShotAutoDeleteClip(left, top, right, bottom);

    /// <summary>
    /// SetDefaultBonusItemEnable: whether a shot cleared into an item leaves a bonus item (<see cref="SetBonusItem(int)"/> says which).
    /// </summary>
    public static void SetDefaultBonusItems(bool enable) => Stg_SetDefaultBonusItemEnable(enable ? 1 : 0);

    /// <summary>
    /// Which item shots cleared from now on leave, in this stage: an item of a sheet that is loaded
    /// (<see cref="Item.LoadItemData"/>). What it is worth is the sheet's <c>bonus_score</c>.
    /// </summary>
    /// <param name="imageId">The item's id in the sheet.</param>
    /// <exception cref="ArgumentException">No sheet that is loaded in this stage has the id.</exception>
    /// <example>
    /// <code>
    /// Item.LoadItemData(ScriptDirectory + "items.toml");
    /// Stage.SetBonusItem(5);
    /// </code>
    /// </example>
    public static void SetBonusItem(int imageId)
    {
        if (Stg_SetBonusItem(imageId) == 0)
            throw new ArgumentException($"No item sheet that is loaded in this stage has an item {imageId}.", nameof(imageId));
    }

    /// <summary>The same with a built-in item (<see cref="ItemType.Bonus"/> at first).</summary>
    /// <exception cref="ArgumentException">There is no built-in item of this type: <see cref="ItemType.ScoreText"/>, for one.</exception>
    public static void SetBonusItem(ItemType type)
    {
        if (type == ItemType.User || Stg_SetBonusItem((int)type) == 0)
            throw new ArgumentException($"{type} is not a built-in item.", nameof(type));
    }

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

    /// <summary>Sine of an angle in degrees (the old <c>sin</c>).</summary>
    public static double Sin(double degrees) => Math.Sin(degrees * ToRad);
    /// <summary>Cosine of an angle in degrees (the old <c>cos</c>).</summary>
    public static double Cos(double degrees) => Math.Cos(degrees * ToRad);
    /// <summary>Tangent of an angle in degrees (the old <c>tan</c>).</summary>
    public static double Tan(double degrees) => Math.Tan(degrees * ToRad);
    /// <summary>The angle of the point (<paramref name="x"/>, <paramref name="y"/>) in degrees, -180 to 180 (the old <c>atan2</c>): <c>Deg.Atan2(py - y, px - x)</c> aims at (px, py).</summary>
    public static double Atan2(double y, double x) => Math.Atan2(y, x) * ToDeg;
    /// <summary>Arcsine, in degrees.</summary>
    public static double Asin(double v) => Math.Asin(v) * ToDeg;
    /// <summary>Arccosine, in degrees.</summary>
    public static double Acos(double v) => Math.Acos(v) * ToDeg;
    /// <summary>Degrees to radians.</summary>
    public static double ToRadians(double degrees) => degrees * ToRad;
}
