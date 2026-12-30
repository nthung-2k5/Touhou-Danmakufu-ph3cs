using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Whose a shot is: the player's hit enemies, the enemies' hit the player.</summary>
public enum ShotOwner
{
    /// <summary>A shot of the player.</summary>
    Player = 0,
    /// <summary>An enemy shot.</summary>
    Enemy = 1,
    /// <summary>Both owners at once - only valid for <see cref="Shot.DeleteInCircle"/>, not shot creation.</summary>
    Both = 2,
}

/// <summary>Which shots a mass delete removes (the old <c>TYPE_ALL</c>, <c>TYPE_SHOT</c>, <c>TYPE_CHILD</c>).</summary>
public enum ShotDeleteType
{
    /// <summary>Every shot, spell-resistant ones too (<c>TYPE_ALL</c>).</summary>
    All = 0,
    /// <summary>Every shot that is not spell-resistant (<c>TYPE_SHOT</c>).</summary>
    ShotOnly = 1,
    /// <summary>The old <c>TYPE_CHILD</c>; deletes as <see cref="All"/> does.</summary>
    Child = 2,
}

/// <summary>
/// What GetShotDataInfoA1 tells about a graphic of a shot sheet: the first frame's source rectangle (left, top, right, bottom), its
/// blend modes, alpha, delay colour and delay graphic, how many frames it has, whether its angle is fixed, its spin range (degrees per
/// frame) and its hit circles.
/// </summary>
/// <param name="SourceRect">The first frame's rectangle in the sheet's texture.</param>
/// <param name="Blend">How it is drawn.</param>
/// <param name="DelayBlend">How its spawn effect is drawn.</param>
/// <param name="Alpha">Its opacity, 0 to 255.</param>
/// <param name="DelayColor">The colour of its spawn effect.</param>
/// <param name="DelayGraphic">The graphic its spawn effect shows.</param>
/// <param name="FrameCount">How many frames its animation has.</param>
/// <param name="FixedAngle">Whether it is drawn upright whatever its heading.</param>
/// <param name="AngularVelocityMin">Its spin range, low end, in degrees a frame.</param>
/// <param name="AngularVelocityMax">Its spin range, high end.</param>
/// <param name="HitCircles">Its hit circles, from its centre.</param>
/// <example>
/// <code>
/// if (Shot.DataInfo(DS.BALL_S_RED) is { } info) Console.WriteLine($"{info.FrameCount} frames, {info.HitCircles.Length} hit circles");
/// </code>
/// </example>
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

/// <summary>How a deleted shot goes (the old <c>TYPE_IMMEDIATE</c>, <c>TYPE_FADE</c>, <c>TYPE_ITEM</c>).</summary>
public enum ShotDeleteEffect
{
    /// <summary>Gone at once (<c>TYPE_IMMEDIATE</c>).</summary>
    Immediate = 0,
    /// <summary>Fades out over a few frames, hitting nothing meanwhile (<c>TYPE_FADE</c>).</summary>
    Fade = 1,
    /// <summary>Turns into a bonus item (<c>TYPE_ITEM</c>).</summary>
    ConvertToItem = 2,
}

/// <summary>
/// A bullet or laser (the old <c>ObjShot_*</c>, <c>ObjLaser_*</c> and <c>CreateShot*</c> functions), a stage object: once made it moves,
/// draws, hits and deletes itself off screen by itself, with nothing to call every frame. Fire bullets with
/// <see cref="Fire(float, float, BulletStyle, Motion, Shape, ShotOwner)"/> or <see cref="FireOne"/>; the static members also find,
/// count and delete shots.
/// </summary>
/// <example>
/// <code>
/// Shot[] ring = Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, Motion.Linear(speed: 3), Shape.Ring(24));
/// Shot aimed = Shot.FireOne(Boss.X, Boss.Y, DS.BALL_M_RED, Motion.Linear(speed: 4, aim: true));
/// yield return Wait.Frames(60);
/// foreach (Shot bullet in ring) bullet.FadeDelete();   // a deleted one ignores it
/// if (!aimed.IsDeleted) aimed.Speed = 1;
/// </code>
/// </example>
/// <remarks>A stage holds at most 10000 shots. A pattern fired at a full stage gives the shots that fit; <see cref="FireOne"/> then returns one that is already deleted, never null.</remarks>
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

    /// <summary>
    /// LoadEnemyShotData: loads a shot-data sheet (a <c>.toml</c> file, see docs/scripting/reference/shot-item-sheets.md) that enemy shot graphics come from. Load one before
    /// firing, so that a graphic id names a picture and hit area; the stage framework loads the default sheet (<see cref="DS"/>). False if
    /// it could not be loaded; the log says why.
    /// </summary>
    public static bool LoadEnemyShotData(string path) => Stg_LoadEnemyShotData(path) != 0;

    /// <summary>LoadPlayerShotData: loads the shot-data sheet the player's shots take their graphics from. False if it could not be loaded; the log says why.</summary>
    public static bool LoadPlayerShotData(string path) => Stg_LoadPlayerShotData(path) != 0;

    /// <summary>GetShotCount(TYPE_ALL): how many shots of either owner exist. The stage holds at most 10000; past that, fired shots are dead on arrival.</summary>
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

    /// <summary>CreatePlayerShotA1: a player shot with damage and penetration (how many hits it survives), using the sheet loaded by <see cref="LoadPlayerShotData"/>.</summary>
    public static Shot? CreatePlayerShot(float x, float y, double speed, double angleDegrees, double damage, double penetration, int shotDataId)
    {
        int handle = Stg_CreatePlayerShotA1(x, y, speed, angleDegrees, damage, penetration, shotDataId);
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
