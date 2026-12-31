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
    // What StageScene reads from Dnh_SetSceneResult once the stage is over (see scene/StageScene.cpp)
    private const int SceneLeave = 1;
    private const int SceneRetry = 2;

    private readonly StageRun _run;
    private readonly TaskManager _tasks = new();

    private PauseChoice _choice;

    public PauseController(StageRun run)
    {
        _run = run;
        _tasks.AddNextFrame(Watch());
    }

    public void Tick() => _tasks.Tick();

    /// <summary>The stage is going away: no half-open menu stays behind. (Safe from inside this controller's own task: the stop takes effect when the tick ends.)</summary>
    public void Release() => _tasks.Close(); // (the pause screen's own finally takes it away)

    private IEnumerable<Yield> Watch()
    {
        while (true)
        {
            if (Actions.Pause.IsPressed)
            {
                _run.Paused = true;
                _run.NotifyPause(entered: true);
                if (_run.IsFinished) yield break; // a handler ended the stage
                yield return PauseScreen.Run(picked => _choice = picked);

                if (_choice == PauseChoice.Resume)
                {
                    _run.Paused = false;
                    _run.NotifyPause(entered: false);
                }
                else
                {
                    Dnh_SetSceneResult(_choice == PauseChoice.Retry ? SceneRetry : SceneLeave);
                    _run.Paused = false;
                    _run.Terminate(); // the stage ends at once; the scene acts on the answer
                }
            }
            yield return Wait.Frame;
        }
    }
}
