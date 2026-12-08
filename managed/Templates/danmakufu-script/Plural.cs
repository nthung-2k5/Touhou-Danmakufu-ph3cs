using Danmakufu.Host;

namespace MyScript;

/// <summary>
/// A plural script: one boss scene that plays its steps one after the other (here a normal attack, then a spell card). Each step is a
/// <see cref="BossStep"/>; the boss, its life bar, the timer and the spell-card announcement belong to the scene. The script ends by
/// itself once the last step is over. Run it as a stage, or let a stage script start it.
/// </summary>
[Script(ScriptType.Plural, Title = "MyScript", Text = "A normal attack, then a spell card")]
public sealed class MyPlural : DanmakufuScript
{
    private BossScene _scene = null!;

    public override void Initialize()
    {
        // Usually one boss scene is enough; its steps play in order
        _scene = new BossScene();
        _scene.Add(0, new FirstAttack());
        _scene.Add(0, new SpellCard());
        AddTask(_scene.Run());
    }

    public override IEnumerable<Yield> MainLoop()
    {
        while (!_scene.IsDeleted) yield return Wait.Frame;
    }
}

/// <summary>The normal attack: a ring of shots aimed at the player every 40 frames, until the boss' life is gone.</summary>
public sealed class FirstAttack : BossStep
{
    public override double Life => 300;

    public override void Initialize() => Boss.MoveTo(Stage.FrameWidth / 2, 90, 60);

    public override IEnumerable<Yield> MainLoop()
    {
        // The boss can be hurt by the player's shots (a circle of 32) and hurts the player on contact (24): shapes attached once
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));

        yield return Wait.Frames(60); // wait until the boss has arrived

        while (Boss.Life > 0)
        {
            double toPlayer = Deg.Atan2(Player.Current!.Y - Boss.Y, Player.Current!.X - Boss.X);
            for (int i = 0; i < 12; i++)
                Shot.CreateA1(Boss.X, Boss.Y, 2.5f, (float)(toPlayer + i * 30), DS.BALL_M_RED, 15);

            for (int frame = 0; frame < 40 && Boss.Life > 0; frame++)
            {
                yield return Wait.Frame;
            }
        }

        Boss.Delete();
        CloseScript();
    }
}

/// <summary>
/// A spell card: the scene announces it, runs a timer and pays <see cref="SpellScore"/> when the player gets through without being hit
/// or bombing. The step ends when the boss' life is gone or the timer runs out.
/// </summary>
public sealed class SpellCard : BossStep
{
    public override double Life => 300;
    public override bool IsSpell => true;
    public override double TimerSeconds => 40;
    public override long SpellScore => 100000;

    public override IEnumerable<Yield> MainLoop()
    {
        // The boss can be hurt by the player's shots (a circle of 32) and hurts the player on contact (24): shapes attached once
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));

        yield return Wait.Frames(60);

        int turn = 0;
        while (Boss.Life > 0)
        {
            // A fan of shots that sweeps from side to side
            double sweep = 90 + Math.Sin(turn * 0.15) * 50;
            for (int i = -3; i <= 3; i++)
                Shot.CreateA1(Boss.X, Boss.Y, 2f, (float)(sweep + i * 12), DS.RICE_S_BLUE, 10);

            turn++;
            for (int frame = 0; frame < 8 && Boss.Life > 0; frame++)
            {
                yield return Wait.Frame;
            }
        }

        Boss.Delete();
        CloseScript();
    }
}
