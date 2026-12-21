namespace Danmakufu.Host;

/// <summary>What the pause screen answered.</summary>
public enum PauseChoice
{
    /// <summary>Carry on with the stage.</summary>
    Resume,

    /// <summary>Stop the stage.</summary>
    End,

    /// <summary>Start the stage again.</summary>
    Retry,
}

/// <summary>
/// The pause screen of Default_Pause.txt: the stage area dims and a menu offers to carry on, stop the stage, or start again. A
/// package pauses the stage it started and shows it from a task of its own (a stage run from the script list has it on the pause key):
/// <code>
/// run.Paused = true;
/// PauseChoice choice = await PauseScreen.Show();
/// run.Paused = false;
/// </code>
/// Stopping the task that shows it takes the screen away.
/// </summary>
public static class PauseScreen
{
    private static readonly string[] Labels = ["再開", "再生終了", "最初からやり直す"];

    /// <summary>Shows the pause screen until the player has chosen, and returns the choice.</summary>
    public static async DanmakuTask<PauseChoice> Show()
    {
        var choice = PauseChoice.Resume;
        await Run(picked => choice = picked);
        return choice;
    }

    // The stage area dims down (255 -> 128 over half a second in the original, the rest of the picture stays)
    internal static IEnumerable<Yield> Run(Action<PauseChoice> chosen)
    {
        var dimmer = new Sprite2D { DrawLayer = Layers.Default.Overlay, Color = new Rgb(0, 0, 0), DestRect = Stage.Frame, Alpha = 0 };
        var menu = new TextMenu(Labels, 48, 32);
        try
        {
            // The key that paused has to be let go of first
            while (!Actions.Pause.IsFree) yield return Wait.Frame;

            int frames = 0;
            while (true)
            {
                frames++;
                dimmer.Alpha = Math.Min(frames * 128 / 30, 128);

                int picked = menu.Update();
                if (picked >= 0)
                {
                    chosen((PauseChoice)picked);
                    break;
                }
                if (Actions.Cancel.IsReleased || Actions.Pause.IsReleased)
                {
                    chosen(PauseChoice.Resume);
                    break;
                }
                yield return Wait.Frame;
            }
        }
        finally
        {
            menu.Delete();
            dimmer.Delete();
        }
    }
}
