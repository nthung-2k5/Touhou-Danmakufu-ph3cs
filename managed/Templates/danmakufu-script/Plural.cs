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
            // Twelve shots in a ring, the first one aimed at the player
            Shot.Fire(Boss.X, Boss.Y, new BulletStyle(DS.BALL_M_RED, Delay: 15), Motion.Linear(speed: 2.5, aim: true), Shape.Ring(12));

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

    private TaskHandle _circle = null!;

    public override void Initialize()
    {
        _circle = AddTask(MagicCircle.Run(Scene)); // MagicCircle.cs: yours to change, or to leave out
    }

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
            Shot.Fire(Boss.X, Boss.Y, new BulletStyle(DS.RICE_S_BLUE, Delay: 10), Motion.Linear(speed: 2, angle: sweep),
                Shape.Spread(7, arc: 72));

            turn++;
            for (int frame = 0; frame < 8 && Boss.Life > 0; frame++)
            {
                yield return Wait.Frame;
            }
        }

        Boss.Delete();
        yield return Wait.Until(() => _circle.IsDone); // closing the script would cut its animation off
        CloseScript();
    }
}
