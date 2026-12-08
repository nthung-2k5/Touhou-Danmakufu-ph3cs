using Danmakufu.Host;

namespace MyScript;

/// <summary>A boss attack: the boss flies to the top centre and fires a ring of shots at the player every 40 frames.</summary>
[Script(ScriptType.Single, Title = "MyScript", Text = "A ring of shots every 40 frames")]
public sealed class MyAttack : BossStep
{
    public override double Life => 300;

    public override void Initialize()
    {
        Boss.MoveTo(Stage.FrameWidth / 2, 90, 60);
    }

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
