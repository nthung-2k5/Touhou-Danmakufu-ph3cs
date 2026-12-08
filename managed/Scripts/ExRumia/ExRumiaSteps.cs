using Danmakufu.Host;

namespace ExRumia;

/// <summary>What both steps share: Rumia's sprite follows her movement, and both end the same way.</summary>
public abstract class ExRumiaStep : BossStep
{
    private bool _concentrating;

    /// <summary>The spell card poses "concentrating" while this is set.</summary>
    protected bool ConcentrationMotion
    {
        get => _concentrating;
        set => _concentrating = value;
    }

    /// <summary>Boss hit shapes: 32 for the player's shots, 24 for touching her.</summary>
    protected void AttachColliders() => Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));

    public override void Initialize()
    {
        // Work and Render belong to the boss: they end with her
        AddTask(Work(), owner: Boss);
        AddTask(Render(), owner: Boss);
        AddTask(End());

        Shot.DeleteInCircle(ShotDeleteType.All, ShotDeleteEffect.ConvertToItem, ShotOwner.Enemy, 0, 0); // clear every shot on arrival
    }

    // @MainLoop { yield; } - everything happens in the tasks
    public override IEnumerable<Yield> MainLoop()
    {
        while (true) yield return Wait.Frame;
    }

    /// <summary>The boss's behaviour.</summary>
    protected abstract IEnumerable<Yield> Work();

    /// <summary>The pose to show while standing still.</summary>
    protected virtual RectF StandingPose() => RectF.FromLTRB(64, 1, 127, 64);

    // TRender: pose from the movement direction
    private IEnumerable<Yield> Render()
    {
        Boss.SetTexture(ScriptDirectory + "ExRumia.png");

        while (true)
        {
            double angle = Boss.DirectionAngle;
            double speed = Boss.Speed;
            if (speed == 0) Boss.SetSourceRect(StandingPose());
            else if (Deg.Cos(angle) > 0) Boss.SetSourceRect(RectF.FromLTRB(192, 1, 255, 64));
            else if (Deg.Cos(angle) < 0) Boss.SetSourceRect(RectF.FromLTRB(128, 1, 191, 64));
            Boss.SetDestCenter();

            yield return Wait.Frame;
        }
    }

    // TEnd: when her life runs out - explode, clear the shots, wait a moment, close the step
    private IEnumerable<Yield> End()
    {
        yield return Boss.Defeated;

        float ex = Boss.X;
        float ey = Boss.Y;
        AddTask(DefaultEffects.ExplosionA(ex, ey, 10, 0.6f));
        Shot.DeleteInCircle(ShotDeleteType.All, ShotDeleteEffect.ConvertToItem, ShotOwner.Enemy, 0, 0);
        Boss.Delete();

        yield return Frames(30);

        CloseScript();
    }
}

/// <summary>ExRumia01: Rumia's first, non-spell attack - two spinning rings every 8 frames.</summary>
public sealed class ExRumia01 : ExRumiaStep
{
    private static readonly Shape Ring = Shape.Ring(12);

    public override double Life => 1500;

    public override double TimerSeconds => 60;

    protected override IEnumerable<Yield> Work()
    {
        // Fly to (cx, 60) over 60 frames; she can be hit once she is there
        float cx = Stage.FrameWidth / 2;
        yield return Boss.MoveTo(cx, 60, 60);
        AttachColliders();

        int frame = 0;
        while (true)
        {
            float ex = Boss.X;
            float ey = Boss.Y;

            if (frame % 8 == 0)
            {
                // two rings of 12 turning opposite ways, slowing down
                Shot.Fire(ex, ey, DS.RICE_S_BLUE, Motion.Accel(speed: 7, angle: frame, accel: -0.4f, max: 4), Ring);
                Shot.Fire(ex, ey, DS.RICE_S_RED, Motion.Accel(speed: 5, angle: -frame, accel: -0.4f, max: 3), Ring);
            }

            if (frame == 90)
            {
                float px = Player.Current!.X;
                Boss.MoveTo(px + Stage.Rand(-50, 50), Stage.Rand(20, 50), 60);
            }

            if (frame == 150) frame = 29;

            frame++;
            yield return Wait.Frame;
        }
    }
}

/// <summary>ExRumiaSpell01: "Star Sign - Midnight Reverie", Rumia's first spell card.</summary>
[Script(
    ScriptType.Single,
    Title = "星符「ミッドナイトレヴァリエ」",
    Text = "Exルーミア最初のスペルカード：[r]星符「ミッドナイトレヴァリエ」",
    Image = "./ExRumia(星符「ミッドナイトレヴァリエ」).jpg",
    Background = "script/default_system/Default_Background_IceMountain.txt")]
public sealed class ExRumiaSpell01 : ExRumiaStep
{
    public override double Life => 300;

    public override double TimerSeconds => 60;

    public override long SpellScore => 30000;

    public override void Initialize()
    {
        Boss.SetDamageRate(0.1, 0.1); // takes only 10% damage
        base.Initialize();
        AttachColliders(); // (the original registered the hit circles in @MainLoop, from the first frame)
    }

    protected override RectF StandingPose() =>
        ConcentrationMotion ? RectF.FromLTRB(64, 1, 127, 64) : RectF.FromLTRB(1, 1, 64, 64);

    protected override IEnumerable<Yield> Work()
    {
        float cx = Stage.FrameWidth / 2;
        yield return Boss.MoveTo(cx, 60, 60);

        StartSpell();

        // (this task belongs to the boss: the loop ends with her, and so do the shot tasks it adds)
        while (true)
        {
            yield return Frames(90);
            AddTask(ShotBlue(0, 135));
            AddTask(ShotBlue(180, 45));

            yield return Frames(160);
            AddTask(ShotRed(0, 90));
            AddTask(ShotRed(180, 90));

            yield return Frames(50);
            ConcentrationMotion = true;

            yield return Frames(100);
            ConcentrationMotion = false;
        }
    }

    private IEnumerable<Yield> ShotBlue(float angle1, float angle2) => BigBall(angle1, angle2, DS.BALL_L_BLUE, DS.BALL_S_BLUE);

    private IEnumerable<Yield> ShotRed(float angle1, float angle2) => BigBall(angle1, angle2, DS.BALL_L_RED, DS.BALL_S_RED);

    // The small shots a ball throws: a random speed and direction each
    private static readonly Motion Thrown = Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle());

    // A big ball that slows, turns after 60 frames, and keeps throwing small shots in random directions
    private IEnumerable<Yield> BigBall(float angle1, float angle2, int bigGraphic, int smallGraphic)
    {
        Motion motion = Motion.Accel(speed: 5, angle: angle1, accel: -0.08f, max: 0).After(60, Motion.Linear(speed: 5, angle: angle2));
        Shot ball = Shot.FireOne(Boss.X, Boss.Y, bigGraphic, motion);

        yield return Frames(60);

        // One shot a frame for 300 frames, for as long as the ball exists (nothing, if the shot cap stopped the ball being made)
        ball.Emit(new BulletStyle(smallGraphic, Delay: 60), Thrown, times: 300);
    }
}
