namespace Danmakufu.Host;

/// <summary>What sort of shot a <see cref="Shot"/> is.</summary>
public enum ShotKind
{
    /// <summary>An ordinary bullet.</summary>
    Bullet,
    /// <summary>Grows from where it was made as it travels, its tail lagging behind.</summary>
    LooseLaser,
    /// <summary>A beam in a fixed direction.</summary>
    StraightLaser,
    /// <summary>A trail that follows the shot's own path.</summary>
    CurveLaser,
}

/// <summary>The style of a shot's spawn animation (ObjShot_SetDelayMode).</summary>
public enum DelayStyle
{
    /// <summary>ph3's own spawn animation (<c>DELAY_DEFAULT</c>).</summary>
    Original = 0,
    /// <summary>As in the official games.</summary>
    Zun = 1,
}

public sealed partial class Shot
{
    // ---- finding shots ----

    /// <summary>GetAllShotID: every shot of <paramref name="owner"/>.</summary>
    public static unsafe Shot[] All(ShotOwner owner = ShotOwner.Both)
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_GetAllShotId((int)owner, p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, FromHandle);
    }

    /// <summary>GetShotIdInCircleA1/A2: the shots of <paramref name="owner"/> inside a circle.</summary>
    public static unsafe Shot[] InCircle(ShotOwner owner, float x, float y, float radius)
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_GetShotIdInCircle((int)owner, x, y, radius, p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, FromHandle);
    }

    // ---- what the shot is ----

    /// <summary>Bullet or which laser; null once the shot is gone.</summary>
    public ShotKind? Kind => NativeKind switch
    {
        StageObjectKind.Shot => ShotKind.Bullet,
        StageObjectKind.LooseLaser => ShotKind.LooseLaser,
        StageObjectKind.StraightLaser => ShotKind.StraightLaser,
        StageObjectKind.CurveLaser => ShotKind.CurveLaser,
        _ => null,
    };

    /// <summary>ObjShot_GetImageID / SetGraphic: the id in the shot-data sheet of the graphic (and hit area) the shot has.</summary>
    public int Graphic
    {
        get => Stg_Shot_GetImageId(Handle);
        set => Stg_Shot_SetGraphic(Handle, value);
    }

    /// <summary>ObjShot_SetOwnerType: <see cref="ShotOwner.Player"/> or <see cref="ShotOwner.Enemy"/>.</summary>
    public void SetOwner(ShotOwner owner) => Stg_Shot_SetOwnerType(Handle, (int)owner);

    // ---- hits ----

    /// <summary>ObjShot_SetDamage: what a player shot takes from an enemy.</summary>
    public double Damage
    {
        get => Stg_Shot_GetDamage(Handle);
        set => Stg_Shot_SetDamage(Handle, value);
    }

    /// <summary>ObjShot_SetPenetration: how many hits the shot survives.</summary>
    public double Penetration
    {
        get => Stg_Shot_GetPenetration(Handle);
        set => Stg_Shot_SetPenetration(Handle, value);
    }

    /// <summary>ObjShot_SetSpellResist: a bomb does not clear this shot.</summary>
    public bool SpellResist
    {
        get => Stg_Shot_IsSpellResist(Handle) != 0;
        set => Stg_Shot_SetSpellResist(Handle, value ? 1 : 0);
    }

    /// <summary>ObjShot_SetIntersectionEnable: false makes the shot harmless until it is turned back on.</summary>
    public bool CollisionEnabled
    {
        get => Stg_Shot_GetIntersectionEnable(Handle) != 0;
        set => Stg_Shot_SetIntersectionEnable(Handle, value ? 1 : 0);
    }

    /// <summary>ObjCol_IsIntersected for a player shot: how many frames it has touched an enemy so far. Compare with the last answer.</summary>
    public int HitCount => Stg_Shot_GetHitCount(Handle);

    /// <summary>ObjShot_SetEraseShot: a player shot that clears the enemy shots it touches.</summary>
    public void SetEraseShot(bool enable) => Stg_Shot_SetEraseShot(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetPenetrateShotEnable: a player shot also loses penetration against enemy shots.</summary>
    public void SetPenetrateShots(bool enable) => Stg_Shot_SetPenetrateShotEnable(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetEnemyIntersectionInvalidFrame: the frames before this shot can hit the same enemy again.</summary>
    public void SetEnemyHitInterval(int frames) => Stg_Shot_SetEnemyIntersectionInvalidFrame(Handle, frames);

    /// <summary>ObjShot_SetSpellFactor.</summary>
    public void SetSpellFactor(bool enable) => Stg_Shot_SetSpellFactor(Handle, enable ? 1 : 0);

    /// <summary>
    /// ObjShot_SetIntersectionCircleA1/A2: a hit circle of the shot's own (offset from its centre) instead of the ones of its graphic.
    /// On a laser a shot's own hit areas (circles, rectangles and capsules) replace its line or path, as offsets from its position
    /// (the head of a loose or curved laser).
    /// </summary>
    public void SetHitCircle(float radius, float offsetX = 0, float offsetY = 0) =>
        Stg_Shot_SetIntersectionCircle(Handle, offsetX, offsetY, radius, 0);

    /// <summary>One more hit circle beside those the shot has by <see cref="SetHitCircle"/>, which replaces them all.</summary>
    public void AddHitCircle(float radius, float offsetX, float offsetY) =>
        Stg_Shot_SetIntersectionCircle(Handle, offsetX, offsetY, radius, 1);

    /// <summary>
    /// A hit rectangle of the shot's own, offset in the stage from the shot (it does not turn with it): <paramref name="width"/> runs
    /// along <paramref name="angle"/> (degrees), and <paramref name="cornerRadius"/> rounds the corners within that size. Like
    /// <see cref="SetHitCircle"/> it replaces every hit area the shot had.
    /// </summary>
    public void SetHitRect(float width, float height, float offsetX = 0, float offsetY = 0, float angle = 0, float cornerRadius = 0) =>
        Stg_Shot_SetIntersectionRect(Handle, offsetX, offsetY, width, height, angle, cornerRadius, 0);

    /// <summary>One more hit rectangle beside those the shot has of its own.</summary>
    public void AddHitRect(float width, float height, float offsetX = 0, float offsetY = 0, float angle = 0, float cornerRadius = 0) =>
        Stg_Shot_SetIntersectionRect(Handle, offsetX, offsetY, width, height, angle, cornerRadius, 1);

    /// <summary>A hit capsule of the shot's own: everything within the radius of a segment, in offsets from the shot.</summary>
    public void SetHitCapsule(float radius, float x1, float y1, float x2, float y2) =>
        Stg_Shot_SetIntersectionCapsule(Handle, x1, y1, x2, y2, radius, 0);

    /// <summary>One more hit capsule beside those the shot has of its own.</summary>
    public void AddHitCapsule(float radius, float x1, float y1, float x2, float y2) =>
        Stg_Shot_SetIntersectionCapsule(Handle, x1, y1, x2, y2, radius, 1);

    /// <summary>ObjShot_SetIntersectionScaleXY: stretches the hit circles.</summary>
    public void SetHitScale(float x, float y) => Stg_Shot_SetHitboxScale(Handle, x, y);

    // ---- grazing ----

    /// <summary>ObjShot_IsValidGraze: whether the shot can be grazed now.</summary>
    public bool IsGrazeable => Stg_Shot_IsValidGraze(Handle) != 0;

    /// <summary>ObjShot_SetGrazeFrame: the frames before the shot can be grazed.</summary>
    public void SetGrazeDelay(int frames) => Stg_Shot_SetGrazeFrame(Handle, frames);

    /// <summary>ObjShot_SetGrazeInvalidFrame: the frames after a graze before the shot can be grazed again.</summary>
    public void SetGrazeInterval(int frames) => Stg_Shot_SetGrazeInvalidFrame(Handle, frames);

    // ---- leaving the stage ----

    /// <summary>ObjShot_FadeDelete: starts the fade-out; the shot is gone when it is over.</summary>
    public void FadeDelete() => Stg_Shot_FadeDelete(Handle);

    /// <summary>ObjShot_ToItem: turns the shot into an item where it is.</summary>
    public void ToItem() => Stg_Shot_ToItem(Handle);

    /// <summary>ObjShot_SetItemChange: whether clearing the shot may leave an item.</summary>
    public void SetItemChange(bool enable) => Stg_Shot_SetItemChange(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetAutoDelete: whether the shot is removed once it leaves the playfield.</summary>
    public void SetAutoDelete(bool enable) => Stg_Shot_SetAutoDelete(Handle, enable ? 1 : 0);

    /// <summary>
    /// ObjShot_SetDeleteFrame: the shot goes after this many frames, not counting its delay. It <b>fades out</b> unless
    /// <see cref="SetDeleteFrameEffect"/> says otherwise, so it is there a little longer than that.
    /// </summary>
    public void SetDeleteFrame(int frames) => Stg_Shot_SetDeleteFrame(Handle, frames);

    /// <summary>ObjShot_SetFrameDeleteType: what happens when <see cref="SetDeleteFrame"/>'s time comes.</summary>
    public void SetDeleteFrameEffect(ShotDeleteEffect effect) => Stg_Shot_SetFrameDeleteType(Handle, (int)effect);

    // ---- looks ----

    /// <summary>ObjShot_SetFixedAngle: the picture does not turn with the heading (bullets only).</summary>
    public void SetFixedAngle(bool enable) => Stg_Shot_SetFixedAngle(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetSpinAngularVelocity: the picture turns by this many degrees a frame (bullets only).</summary>
    public void SetSpin(double degreesPerFrame) => Stg_Shot_SetSpinAngularVelocity(Handle, degreesPerFrame);

    /// <summary>ObjShot_SetPositionRounding: drawn at whole pixels.</summary>
    public void SetPositionRounding(bool enable) => Stg_Shot_SetPositionRounding(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetAngleRounding: drawn at angles in steps of this many degrees; 0 turns it off.</summary>
    public void SetAngleRounding(double degrees) => Stg_Shot_SetAngleRounding(Handle, degrees);

    // ---- the spawn animation (the delay): the frames before a shot is solid ----

    /// <summary>ObjShot_GetDelay / SetDelay: the frames of spawn animation left, during which the shot cannot hurt.</summary>
    public int Delay
    {
        get => Stg_Shot_GetDelay(Handle);
        set => Stg_Shot_SetDelay(Handle, value);
    }

    /// <summary>ObjShot_SetDelayMotionEnable: the shot already moves during its delay.</summary>
    public void SetDelayMotion(bool enable) => Stg_Shot_SetDelayMotionEnable(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetDelayAngularVelocity: the delay picture turns by this many degrees a frame.</summary>
    public void SetDelaySpin(double degreesPerFrame) => Stg_Shot_SetDelayAngularVelocity(Handle, degreesPerFrame);

    /// <summary>ObjShot_SetDelayGraphic: the shot-data id of the delay picture.</summary>
    public void SetDelayGraphic(int shotDataId) => Stg_Shot_SetDelayGraphic(Handle, shotDataId);

    /// <summary>ObjShot_SetDelayBlendType.</summary>
    public void SetDelayBlendMode(BlendMode mode) => Stg_Shot_SetDelayBlend(Handle, (int)mode);

    /// <summary>
    /// ObjShot_SetDelayMode: the style of the animation and the easing of its scale and alpha. As in the original, a delay runs its
    /// easing backwards: <see cref="LerpType.Accelerate"/> looks like <see cref="LerpType.Decelerate"/> and the other way round.
    /// </summary>
    public void SetDelayMode(DelayStyle style, LerpType scaleEasing = LerpType.Linear, LerpType alphaEasing = LerpType.Linear) =>
        Stg_Shot_SetDelayMode(Handle, (int)style, (int)scaleEasing, (int)alphaEasing);

    /// <summary>ObjShot_SetDelayScaleParameter: the delay picture's scale when the delay is over, at its start, and how fast it changes.</summary>
    public void SetDelayScale(float end, float start, float rate) => Stg_Shot_SetDelayScale(Handle, end, start, rate);

    /// <summary>ObjShot_SetDelayAlphaParameter: like <see cref="SetDelayScale"/>, for the alpha.</summary>
    public void SetDelayAlpha(float end, float start, float rate) => Stg_Shot_SetDelayAlpha(Handle, end, start, rate);

    /// <summary>ObjShot_SetDelayScalingEnable.</summary>
    public void SetDelayScaling(bool enable) => Stg_Shot_SetDelayScaling(Handle, enable ? 1 : 0);

    /// <summary>ObjShot_SetDelayColor: the tint of the delay picture while <see cref="SetDelayColoring"/> is on.</summary>
    public void SetDelayColor(Rgba color) => Stg_Shot_SetDelayColor(Handle, color.ToArgb());

    /// <summary>ObjShot_SetDelayColoringEnable.</summary>
    public void SetDelayColoring(bool enable) => Stg_Shot_SetDelayColoring(Handle, enable ? 1 : 0);
}
