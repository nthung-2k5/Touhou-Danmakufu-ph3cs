using Danmakufu.Host;

namespace Samples;

/// <summary>SampleB01: ObjPatternShot demonstration - two ring patterns, one cloned from the other.</summary>
[Script(ScriptType.Single, Title = "SampleB01", Text = "SampleB01: ObjPatternShot Demonstrations[r]    Powered by Junko")]
public sealed class SampleB01 : SampleBoss
{
    protected override float RestY => 120;

    public override void Initialize()
    {
        base.Initialize();
        Player.Current!.SetInvincibilityFrame(600000);
        AddTask(TShot());
    }

    private IEnumerable<object?> TShot()
    {
        PatternShot pattern1 = PatternShot.Create()!;

        pattern1.Parent = Boss;
        pattern1.Delay = 12;
        pattern1.Graphic = DS.BALL_S_RED;
        pattern1.SetSpeed(2, 1);
        pattern1.SetAngle(90, 0);
        pattern1.Pattern = PatternType.Ring;
        pattern1.SetShotCount(22, 1);
        pattern1.ShootRadius = 48;

        // Clone the settings, then change what differs
        PatternShot pattern2 = pattern1.Clone()!;
        pattern2.Graphic = DS.BALL_S_PURPLE;
        pattern2.SetSpeed(1, 1);
        pattern2.SetShotCount(10, 1);

        yield return Frames(60);

        int frame = 0;
        while (Boss.Life > 0)
        {
            if (frame % 30 == 0)
            {
                pattern1.SetBasePointOffsetCircle(Stage.Rand(0, 360), 32);
                pattern1.Fire();
            }

            if (frame % 40 == 0 && frame > 75)
            {
                foreach (float x in new[] { 288f, 96f })
                {
                    pattern2.SetBasePoint(x, 144);
                    pattern2.SetBasePointOffsetCircle(Stage.Rand(0, 360), 32);
                    pattern2.SetAngle(Stage.Rand(0, 360), 0);
                    pattern2.Fire();
                }
            }

            frame++;
            yield return null;
        }

        pattern1.Delete();
        pattern2.Delete();
    }
}

/// <summary>SampleB02: pattern transforms - arrows that wait, accelerate and curve.</summary>
[Script(ScriptType.Single, Title = "SampleB02", Text = "SampleB02: ObjPatternShot Transforms 1")]
public sealed class SampleB02 : SampleBoss
{
    protected override float RestY => 120;

    public override void Initialize()
    {
        base.Initialize();
        AddTask(TShot());
    }

    private IEnumerable<object?> TShot()
    {
        PatternShot pattern = PatternShot.Create()!;

        pattern.Parent = Boss;
        pattern.Pattern = PatternType.Arrow;
        pattern.Delay = 12;
        pattern.Graphic = DS.SCALE_BLUE;
        pattern.SetSpeed(1.5, 1.2);
        pattern.SetShotCount(3, 5);

        pattern.AddTransform(TransformType.Wait, 20);
        pattern.AddTransform(TransformType.AddSpeedAngle, 900, 0, 0.015, 0);
        pattern.ShootRadius = 32;

        yield return Frames(60);

        int frame = 0;
        while (Boss.Life > 0)
        {
            pattern.SetAngle(Stage.Rand(0, 360), 6);

            double angularVelocity = 6.4 * Deg.Sin(frame * 8);
            pattern.SetTransform(2, TransformType.AngularMove, 30, angularVelocity, 2);

            pattern.Fire();

            frame++;
            yield return Frames(10);
        }
    }
}

/// <summary>SampleB03: harder transforms - a ring that decelerates in steps, changes graphic/blend and re-aims.</summary>
[Script(ScriptType.Single, Title = "SampleB03", Text = "SampleB03: ObjPatternShot Transforms 2 : Transform Harder")]
public sealed class SampleB03 : SampleBoss
{
    protected override float RestY => 120;

    public override void Initialize()
    {
        base.Initialize();
        Player.Current!.SetInvincibilityFrame(600000);
        AddTask(TShot());
    }

    private IEnumerable<object?> TShot()
    {
        PatternShot pattern = PatternShot.Create()!;

        pattern.Parent = Boss;
        pattern.Pattern = PatternType.Ring;
        pattern.Delay = 12;
        pattern.Graphic = DS.BALL_S_RED;
        pattern.SetSpeed(2, 1.2);
        pattern.SetShotCount(16, 1);
        pattern.InitialBlend = BlendMode.AddArgb;

        pattern.AddTransform(TransformType.Wait, 20);
        pattern.AddTransform(TransformType.NDecelChange, 25, 5, 1, 2.7, 10.12); // think of Aunn's first spell
        pattern.AddTransform(TransformType.AddPatternA1, 0, 0, StgObject.NoChange);
        pattern.AddTransform(TransformType.Wait, 60);
        pattern.AddTransform(TransformType.BlendChange, (double)BlendMode.Alpha);
        pattern.AddTransform(TransformType.GraphicChange, DS.RICE_S_RED);
        pattern.AddTransform(TransformType.ToSpeedAngle, 60, 1.8, StgObject.NoChange);

        yield return Frames(60);

        int frame = 0;
        while (Boss.Life > 0)
        {
            pattern.SetAngle(Stage.Rand(0, 360), 0);

            pattern.SetTransform(1, TransformType.NDecelChange, 25, 5, 1, 2.7, 14 * Deg.Sin(frame * 6));

            pattern.Fire();

            frame++;
            yield return Frames(4);
        }
    }
}

/// <summary>SampleB04: "14 Werewolves" - rings of curve lasers that bend through six angle changes.</summary>
[Script(ScriptType.Single, Title = "SampleB04", Text = "SampleB04: ObjPatternShot Transforms 3 : 14 Werewolves[r]Transformation")]
public sealed class SampleB04 : SampleBoss
{
    protected override float RestY => 224;

    protected override double BossLife => 2500;

    public override void Initialize()
    {
        base.Initialize();
        Player.Current!.SetInvincibilityFrame(6000000);
        AddTask(TShot());
    }

    private IEnumerable<object?> TShot()
    {
        yield return Frames(90);
        while (Boss.Life > 0)
        {
            AddTask(Werewolves(1, DS.RICE_M_PURPLE));
            yield return Frames(330);
            AddTask(Werewolves(-1, DS.RICE_M_RED));
            yield return Frames(330);
        }
    }

    private IEnumerable<object?> Werewolves(int dir, int graphic)
    {
        if (Boss.Life <= 0) yield break;

        PatternShot pattern = PatternShot.Create()!;

        pattern.Parent = Boss;
        pattern.Pattern = PatternType.Ring;
        pattern.Kind = PatternShotKind.CurveLaser;

        pattern.Delay = 0;
        pattern.Graphic = graphic;

        pattern.SetAngle(Stage.Rand(0, 360), 0);
        pattern.SetSpeed(6, 6);

        pattern.SetShotCount(28, 1);
        pattern.SetLaserParameter(8, 128);

        pattern.AddTransform(TransformType.AddSpeedAngle, 30, 0, 0, -8 * dir);
        pattern.AddTransform(TransformType.AddSpeedAngle, 30, 30, 0, 8 * dir);
        pattern.AddTransform(TransformType.AddSpeedAngle, 30, 60, -0.12, -4 * dir);
        pattern.AddTransform(TransformType.AddSpeedAngle, 30, 90, 0, 4 * dir);
        pattern.AddTransform(TransformType.AddSpeedAngle, 30, 120, 0, -8 * dir);
        pattern.AddTransform(TransformType.AddSpeedAngle, 45, 150, 0, 7 * dir);

        pattern.Fire();

        pattern.Delete();
        yield break;
    }
}
