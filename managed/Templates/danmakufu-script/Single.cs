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
        yield return Wait.Frames(60); // wait until the boss has arrived

        while (Boss.Life > 0)
        {
            Player player = Player.Current!;
            double toPlayer = Deg.Atan2(player.Y - Boss.Y, player.X - Boss.X);

            for (int i = 0; i < 12; i++)
                Shot.CreateA1(Boss.X, Boss.Y, 2.5f, (float)(toPlayer + i * 30), DS.BALL_M_RED, 15);

            // The boss can be hurt by the player's shots and hurts the player on contact
            for (int frame = 0; frame < 40 && Boss.Life > 0; frame++)
            {
                Boss.SetIntersectionCircleToShot(Boss.X, Boss.Y, 32);
                Boss.SetIntersectionCircleToPlayer(Boss.X, Boss.Y, 24);
                yield return Wait.Frame;
            }
        }

        Boss.Delete();
        CloseScript();
    }
}
