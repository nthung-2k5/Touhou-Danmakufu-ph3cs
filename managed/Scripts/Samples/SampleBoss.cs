using Danmakufu.Host;

namespace Samples;

/// <summary>
/// The shared start of SampleA01-A03: a boss that flies in to (centre, y) over 60 frames, with a 500-life request
/// (the old @Event EV_REQUEST_LIFE) and the per-frame hit circles. Each sample supplies its attack.
/// </summary>
public abstract class SampleBoss : BossStep
{
    /// <summary>Where the boss settles (y); x is the centre of the playfield.</summary>
    protected abstract float RestY { get; }

    /// <summary>The boss's life (the old @Event EV_REQUEST_LIFE answer).</summary>
    protected virtual double BossLife => 500;

    public override double Life => BossLife;

    /// <summary>Called once per frame with the boss position (before the hit circles are registered).</summary>
    protected virtual void Attack(float ex, float ey) { }

    public override void Initialize()
    {
        // The boss object (with its life) is created by the boss scene wrapping this script
        // Boss image: the 64x64 cell at (64,1), drawn centred
        Boss.SetTexture(ScriptDirectory + "ExRumia.png");
        Boss.SetSourceRect(RectF.FromLTRB(64, 1, 127, 64));
        Boss.SetDestCenter();

        // Move to (cx, RestY) over 60 frames
        Boss.MoveTo(Stage.FrameWidth / 2, RestY, 60);
    }

    public override IEnumerable<object?> MainLoop()
    {
        while (true)
        {
            float ex = Boss.X;
            float ey = Boss.Y;

            Attack(ex, ey);

            // Hit circles: 32 for player shots, 24 for touching the boss - registered every frame
            Boss.SetIntersectionCircleToShot(ex, ey, 32);
            Boss.SetIntersectionCircleToPlayer(ex, ey, 24);

            if (Boss.Life <= 0)
            {
                // Life 0: finish at once (a real script would play an explosion task first)
                Boss.Delete();
                CloseScript();
                yield break;
            }

            yield return null;
        }
    }
}

