namespace Danmakufu.Host;

/// <summary>
/// The pause key of a stage run from the script list (the original's STG scene did this with Default_Pause.txt): the stage is held
/// and the pause menu comes up - carry on, stop (back to the script list), or start the stage again. It is not part of the stage's
/// frames: <see cref="StageRun"/> ticks it even while the stage is held. A package that starts stages with
/// <see cref="DanmakufuScript.StartStage"/> handles the pause key itself and does not get one, and neither does a stage that plays
/// back a replay.
/// </summary>
internal sealed class PauseController
{
    /// <summary>What the pause menu answered.</summary>
    private enum Choice
    {
        Resume,
        End,
        Retry,
    }

    // What StageScene reads from Dnh_SetSceneResult once the stage is over (see Scene/StageScene.cpp)
    private const int SceneLeave = 1;
    private const int SceneRetry = 2;

    private static readonly string[] Labels = ["再開", "再生終了", "最初からやり直す"];

    private readonly StageRun _run;
    private readonly TaskManager _tasks = new();

    private Sprite2D? _dimmer;
    private TextMenu? _menu;
    private Choice _choice;

    public PauseController(StageRun run)
    {
        _run = run;
        _tasks.Add(Watch());
    }

    public void Tick() => _tasks.Tick();

    /// <summary>The stage is going away: no half-open menu stays behind. (Safe from inside this controller's own task: the stop takes effect when the tick ends.)</summary>
    public void Release()
    {
        _tasks.RequestStop();
        _menu?.Delete();
        _dimmer?.Delete();
        _menu = null;
        _dimmer = null;
    }

    private IEnumerable<Yield> Watch()
    {
        while (true)
        {
            if (Player.GetKeyState(VirtualKey.Pause) == KeyState.Push)
            {
                _run.Hold(true);
                _run.NotifyPause(entered: true);
                if (_run.IsFinished) yield break; // a handler ended the stage
                yield return Run();

                if (_choice == Choice.Resume)
                {
                    _run.Hold(false);
                    _run.NotifyPause(entered: false);
                }
                else
                {
                    Dnh_SetSceneResult(_choice == Choice.Retry ? SceneRetry : SceneLeave);
                    _run.Hold(false);
                    _run.Terminate(); // the stage ends at once; the scene acts on the answer
                }
            }
            yield return Wait.Frame;
        }
    }

    // The pause screen: the stage area dims down (255 -> 128 over half a second in the original, the rest of the picture stays)
    private IEnumerable<Yield> Run()
    {
        _dimmer = new Sprite2D { Layer = RenderLayer.Stage, RenderPriority = 2, Color = new Rgb(0, 0, 0), DestRect = Stage.Frame, Alpha = 0 };
        _menu = new TextMenu(Labels, 48, 32);

        // The key that paused has to be let go of first
        while (Player.GetKeyState(VirtualKey.Pause) != KeyState.Free) yield return Wait.Frame;

        int frames = 0;
        while (true)
        {
            frames++;
            _dimmer.Alpha = Math.Min(frames * 128 / 30, 128);

            int picked = _menu.Update();
            if (picked >= 0)
            {
                _choice = (Choice)picked;
                break;
            }
            if (Player.GetKeyState(VirtualKey.Cancel) == KeyState.Pull || Player.GetKeyState(VirtualKey.Pause) == KeyState.Pull)
            {
                _choice = Choice.Resume;
                break;
            }
            yield return Wait.Frame;
        }

        _menu.Delete();
        _dimmer.Delete();
        _menu = null;
        _dimmer = null;
    }
}
