using Danmakufu.Host;

namespace MyScript;

/// <summary>
/// A player (a character): creates the player object and drives it - pose, shots, bombs. The engine moves the player with the arrow
/// keys; this script follows what happens to it through the stage's signals (<c>Events.PlayerSpell</c>, <c>Events.PlayerHit</c>, ...). It is listed by the player-select
/// screen, and a stage uses the one chosen there.
///
/// It borrows the picture and the shot sheet of the engine's default player (Rumia), so that it plays at once: replace
/// <see cref="Assets"/> with your own files: put them in this project's assets/ folder, which the build copies next to the DLL, and
/// load them from the DLL's folder. A player has no <c>ScriptDirectory</c>; ask for its assembly's folder instead:
/// <c>private static readonly string Assets = Scheduler.DirectoryOf(typeof(MyPlayer).Assembly);</c>
/// </summary>
[Script(ScriptType.Player, Title = "MyScript", Text = "Three shots forward, a bomb that clears the screen", ReplayName = "MyScript")]
public sealed class MyPlayer : PlayerScript
{
    private const string Assets = "script/player/default_player/";

    // The standing pose of Default_Player_Rumia.png (left / top / right / bottom)
    private static readonly RectF Pose = RectF.FromLTRB(1, 5, 49, 60);

    public override void Create()
    {
        Shot.LoadPlayerShotData(Assets + "Default_Player_RumiaShotData.txt");

        Player = Player.Create();
        Player.SetTexture(Assets + "Default_Player_Rumia.png");
        Player.SetSourceRect(Pose);
        Player.SetDestRect(new RectF(-Pose.Width / 2, -Pose.Height / 2, Pose.Width, Pose.Height));
        Player.Collider(Collider.Circle(1), graze: 20); // a hit circle of radius 1, and a graze ring 20 outside it

        Events.PlayerSpell.Connect(Bomb);
        Events.PlayerShootdown.Connect(StageFramework.CountShootdown); // the player was hit and no bomb saved it: a miss
        Events.PlayerRebirth.Connect(Rebirth);
    }

    /// <summary>Starts the player's tasks in the stage framework's task manager.</summary>
    public override void Run(TaskManager tasks) => tasks.Add(Shooting());

    // Holding the shot key fires three shots every 6 frames
    private IEnumerable<Yield> Shooting()
    {
        int frame = 0;
        while (true)
        {
            KeyState shot = Player.GetKeyState(VirtualKey.Shot);
            bool firing = Player.State == PlayerState.Normal && shot is KeyState.Push or KeyState.Hold;
            if (firing && frame++ % 6 == 0)
            {
                float x = Player.X, y = Player.Y - 16;
                Shot.CreatePlayerShot(x, y, 15, 265, 1.5, 2, 1);
                Shot.CreatePlayerShot(x, y, 15, 270, 1.7, 3, 1);
                Shot.CreatePlayerShot(x, y, 15, 275, 1.5, 2, 1);
            }
            yield return Wait.Frame;
        }
    }

    // The bomb: the engine already checked the stock (Player.Spell) - clear every enemy shot and be invincible for three seconds
    private void Bomb()
    {
        StageFramework.CountBomb(); // a spell card is not "captured" if the player bombed
        Player.SetInvincibilityFrame(180);
        Shot.DeleteInCircle(ShotDeleteType.All, ShotDeleteEffect.Fade, ShotOwner.Enemy, Player.X, Player.Y);
    }

    // Back in play after a miss: a fresh bomb stock and a moment of invincibility
    private void Rebirth()
    {
        Player.Spell = 3;
        Player.SetInvincibilityFrame(180);
    }
}
