using Danmakufu.Host;

namespace MyScript;

/// <summary>
/// A stage: MainLoop is the stage's timeline. Wait with <c>yield return Wait.Frames(n)</c>, start boss fights with
/// <see cref="DanmakufuScript.StartScript"/> and finish with <see cref="DanmakufuScript.CloseStage"/>.
/// </summary>
[Script(ScriptType.Stage, Title = "MyScript", Text = "A stage")]
public sealed class MyStage : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Frames(60);

        // Shots can be fired from anywhere: here, a falling line every half second for ten seconds
        for (int i = 0; i < 20; i++)
        {
            for (int x = 40; x < Stage.FrameWidth; x += 60)
                Shot.Fire(x, 0, new BulletStyle(DS.RICE_S_BLUE, Delay: 10), Motion.Linear(speed: 2, angle: 90));

            yield return Wait.Frames(30);
        }

        yield return Wait.Frames(120);
        CloseStage();
    }
}
