using Danmakufu.Host;

namespace Samples;

/// <summary>SampleA01: one shot straight down every 60 frames.</summary>
[Script(ScriptType.Single, Title = "SampleA01", Text = "SampleA01：弾を真下に出す")]
public sealed class SampleA01 : SampleBoss
{
    private int _frame;

    protected override float RestY => 60;

    protected override void Attack(float ex, float ey)
    {
        if (_frame == 60)
        {
            // speed 3, angle 90 (straight down), 30 frames of delay
            Shot.CreateA1(ex, ey, 3, 90, DS.BALL_S_RED, 30);
            _frame = 0;
        }
        _frame++;
    }
}

/// <summary>SampleA02: a 5-way fan aimed at the player every 60 frames.</summary>
[Script(ScriptType.Single, Title = "SampleA02", Text = "SampleA02：自機方向へ5WAY")]
public sealed class SampleA02 : SampleBoss
{
    private int _frame;

    protected override float RestY => 60;

    protected override void Attack(float ex, float ey)
    {
        if (_frame == 60)
        {
            Player player = Player.Current!;
            double angleToPlayer = Deg.Atan2(player.Y - ey, player.X - ex);

            // angle = -30, -15, 0, 15, 30 around the line to the player
            for (double angle = -30; angle <= 30; angle += 15)
                Shot.CreateA1(ex, ey, 3, (float)(angle + angleToPlayer), DS.RICE_S_BLUE, 30);

            _frame = 0;
        }
        _frame++;
    }
}

/// <summary>SampleA03: a ring of shots that all turn towards the player 60 frames after firing.</summary>
[Script(ScriptType.Single, Title = "SampleA03", Text = "SampleA03：一定時間で自機方向へ角度を変える弾")]
public sealed class SampleA03 : SampleBoss
{
    private int _frame;
    private Player _player = null!;

    protected override float RestY => 120;

    public override void Initialize()
    {
        _player = Player.Current!;
        base.Initialize();
    }

    protected override void Attack(float ex, float ey)
    {
        if (_frame == 180)
        {
            // 24 shots, 15 degrees apart
            for (int angle = 0; angle < 360; angle += 15)
            {
                // speed 5 slowing down by 0.10 per frame, never below 1
                Shot? shot = Shot.CreateA2(ex, ey, 5, angle, -0.10f, 1, DS.RICE_S_BLUE, 30);

                // At frame 60 after firing: speed 3, angle 0 measured from the line to the player
                shot?.AddPattern(60, speed: 3, angle: 0, acceleration: 0, maxSpeed: 3, angularVelocity: 0, relativeTo: _player);
            }
            _frame = 0;
        }
        _frame++;
    }
}
