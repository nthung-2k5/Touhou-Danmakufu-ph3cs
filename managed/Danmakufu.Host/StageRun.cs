namespace Danmakufu.Host;

/// <summary>How a <see cref="StageRun"/> ended (the old <c>STAGE_RESULT_*</c>).</summary>
public enum StageResult
{
    /// <summary>Still going.</summary>
    Running,

    /// <summary>The stage script finished (or closed the stage) with the player still alive.</summary>
    Cleared,

    /// <summary>The player ran out of lives.</summary>
    PlayerDown,

    /// <summary>Ended from outside (<see cref="StageRun.Terminate"/>).</summary>
    BrokenOff,
}

/// <summary>
/// One stage being played: a script together with the stage framework around it (default player, HUD, boss scene for
/// <see cref="BossStep"/> scripts - see <see cref="StageFramework"/>). <see cref="Scheduler"/> runs one for every stage
/// script it loads; package scripts start them with <see cref="DanmakufuScript.StartStage"/> (the old
/// <c>InitializeStageScene</c> / <c>StartStageScene</c> / <c>GetStageSceneState</c>).
/// </summary>
/// <remarks>The framework state is process-wide, so only one stage can run at a time.</remarks>
public sealed class StageRun
{
    /// <summary>Frames the stage stays up after the script itself has finished (the original's <c>loop(300){yield;}</c>).</summary>
    public const int EndDelayFrames = 300;

    private readonly TaskManager _framework = new();
    private readonly TaskManager _tasks = new();
    private readonly BossScene? _scene;
    private readonly DanmakufuScript? _script; // the stage script itself (a boss scene's steps are reached through _scene)
    private int _endFrames = -1;
    private int _frames;

    public StageResult Result { get; private set; } = StageResult.Running;

    public bool IsFinished => Result != StageResult.Running;

    /// <summary>Wipe the native stage (every object, shot, the player ...) the moment the run ends - what a package script needs between stages.</summary>
    internal bool ResetStageOnFinish { get; init; }

    private readonly StageReplay? _replay;

    /// <summary>True while a recorded stage is being played back.</summary>
    public bool IsReplay => _replay is { Playing: true };

    private ScriptLoadContext? _playerContext;

    /// <summary>The chosen player's #ReplayName (what a saved replay shows as the player).</summary>
    public string PlayerReplayName { get; private set; } = "";

    internal StageRun(
        DanmakufuScript script, string scriptDirectory, ScriptAttribute? info, StageReplay? replay = null,
        PlayerChoice? player = null)
    {
        _replay = replay;
        try
        {
            if (replay is not null) StartReplay(replay);
            _framework.Add(DispatchEvents()); // first, so the others see this frame's events handled
            StageFramework.Begin(_framework, info, LoadPlayer(player ?? PlayerChoice.Default));

            if (script is BossStep step)
            {
                // A Single script is one step of a boss scene (the original wrapped it in System_SingleStage.txt):
                // the scene creates the boss, runs the script as its step and drives the HUD.
                _scene = new BossScene();
                _scene.Add(0, step);
                _framework.Add(_scene.Run());
            }
            else
            {
                _script = script;
                script.Attach(_tasks, scriptDirectory);
                script.Initialize();
                _tasks.Add(script.MainLoop()); // MainLoop is always the script's first task
            }
        }
        catch
        {
            Release(resetStage: false);
            throw;
        }
    }

    /// <summary>One frame: framework (player, HUD) first, then the script - like the original's task priorities.</summary>
    internal void Tick()
    {
        if (IsFinished) return;

        if (StageFramework.StageClosed)
        {
            Finish(StageFramework.PlayerIsOut ? StageResult.PlayerDown : StageResult.Cleared);
            return;
        }

        _frames++;
        _framework.Tick();
        _tasks.Tick();

        if (StageTrace.Active is { } trace)
        {
            trace.Sample(_frames);
            if (trace.FrameLimitReached)
            {
                Finish(StageResult.BrokenOff);
                return;
            }
        }

        // A boss-scene script is over once the scene has played every step; otherwise when MainLoop and every task
        // it (transitively) spawned have all finished.
        bool scriptDone = _scene is not null ? _scene.IsDeleted : _tasks.Count == 0;
        if (scriptDone && _endFrames < 0)
        {
            Console.Error.WriteLine("[StageRun] all tasks finished");
            _endFrames = 0;
        }

        if (_endFrames >= 0)
        {
            _endFrames++;
            if (_endFrames >= EndDelayFrames || StageFramework.PlayerIsOut)
                Finish(StageFramework.PlayerIsOut ? StageResult.PlayerDown : StageResult.Cleared);
        }
        else if (StageFramework.PlayerIsOut)
        {
            // Game over: let the shots clear for a moment, then leave.
            Console.Error.WriteLine("[StageRun] player is out");
            _tasks.Clear();
            _endFrames = 0;
        }
    }

    // Hands the native stage's events (hits, grazes, items, bombs ...) to the player, the stage script and the active boss
    // step. It is a task of the framework, so whatever a handler starts begins on the next frame, like anything spawned by a task.
    private IEnumerable<object?> DispatchEvents()
    {
        var buffer = new StgEvent[256];
        while (true)
        {
            int count;
            do
            {
                count = StageEvents.Drain(buffer);
                for (int i = 0; i < count; i++)
                {
                    StageFramework.Player?.Dispatch(buffer[i]);
                    _script?.Dispatch(buffer[i]);
                    _scene?.ActiveStep?.Dispatch(buffer[i]);
                }
            } while (count == buffer.Length);
            yield return null;
        }
    }

    // Record from this very frame on, or restore the recorded seed and feed the recorded keys. Either way the keys read as
    // free until the first stage frame, so the start does not depend on what the player was holding.
    private static void StartReplay(StageReplay replay)
    {
        if (replay.IsRecorded)
        {
            replay.Playing = true;
            Stage.RandSeed = replay.Seed;
            ReplayInput.Play(replay.Keys);
        }
        else
        {
            // Re-seeding with its own seed makes the sequence start from the same state it will have on playback
            replay.Seed = Stage.RandSeed;
            Stage.RandSeed = replay.Seed;
            ReplayInput.Record();
        }
    }

    // The player script lives in its own collectible context, like every script, and goes away with the stage
    private PlayerScript LoadPlayer(PlayerChoice choice)
    {
        string path = Path.GetFullPath(choice.AssemblyPath);
        _playerContext = new ScriptLoadContext(path);

        Type? type = _playerContext.LoadFromAssemblyPath(path).GetType(choice.TypeName);
        if (type is null || !typeof(PlayerScript).IsAssignableFrom(type))
            throw new InvalidOperationException($"'{choice.TypeName}' in '{choice.AssemblyPath}' is not a player script.");

        PlayerReplayName = type.GetCustomAttributes(typeof(ScriptAttribute), false)
            is [ScriptAttribute { ReplayName.Length: > 0 } attribute, ..] ? attribute.ReplayName : type.Name;

        return (PlayerScript)Activator.CreateInstance(type)!;
    }

    private void UnloadPlayer()
    {
        _playerContext?.Unload();
        _playerContext = null;
    }

    /// <summary>Ends the stage right now (the old <c>TerminateStageScene</c>).</summary>
    public void Terminate()
    {
        if (!IsFinished) Finish(StageResult.BrokenOff);
    }

    private void Finish(StageResult result)
    {
        Result = result;
        StageTrace.Active?.Complete(result); // before the stage state is torn down
        Console.Error.WriteLine($"[StageRun] finished: {result}, frame {_frames}, score {Stage.Score}, graze {Stage.Graze}{(IsReplay ? " (replay)" : "")}");
        if (_replay is not null)
        {
            if (!_replay.Playing) // a recording: keep what was pressed and how it ended
            {
                _replay.Keys = ReplayInput.Recorded();
                _replay.Score = Stage.Score;
            }
            ReplayInput.Stop();
        }
        _tasks.Clear();
        _framework.Clear();
        StageFramework.End();
        UnloadPlayer();
        if (ResetStageOnFinish) Stage.Reset();
    }

    /// <summary>Stops everything without a result - the scheduler dropping a script mid-stage.</summary>
    internal void Release(bool resetStage)
    {
        _tasks.Clear();
        _framework.Clear();
        StageFramework.End();
        UnloadPlayer();
        if (Result == StageResult.Running)
        {
            Result = StageResult.BrokenOff;
            StageTrace.Active?.Complete(Result);
            if (_replay is not null) ReplayInput.Stop();
        }
        if (resetStage) Stage.Reset();
    }
}
