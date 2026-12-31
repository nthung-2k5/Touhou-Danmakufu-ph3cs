namespace Danmakufu;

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
/// <example>
/// <code>
/// StageRun run = StartStage(new StageOne(), holdWhenOver: true);
/// while (!run.IsFinished)
/// {
///     if (run.IsHeld &amp;&amp; !run.Continue(lives: 2)) run.Close();   // out of lives: go on, or leave
///     yield return Wait.Frame;
/// }
/// if (run.Result == StageResult.Cleared) StartStage(new StageTwo(), carry: run.EndState);
/// </code>
/// </example>
public sealed class StageRun
{
    /// <summary>Frames the stage stays up after the script itself has finished (the original's <c>loop(300){yield;}</c>).</summary>
    public const int EndDelayFrames = 300;

    private readonly TaskManager _framework = new();
    private readonly TaskManager _tasks = new();
    private readonly BossScene? _scene;
    private readonly DanmakufuScript? _script; // the stage script itself (a boss scene's steps are reached through BossScene.Current)
    // The engine's rules of this run (script_core/StageRules, which Luau's stages follow too): which frames run, how the stage ends, its
    // pauses, slow motion, replay and trace. 0 before it starts and once the stage is torn down; what they said last stays here.
    private int _run;
    private PauseController? _pause; // the pause key's menu (stages run from the script list), ticked even while the stage is held

    /// <summary>How the stage ended; <see cref="StageResult.Running"/> while it plays.</summary>
    public StageResult Result { get; private set; } = StageResult.Running;

    /// <summary>Whether the stage has ended.</summary>
    public bool IsFinished => Result != StageResult.Running;

    private StageState? _endState;

    /// <summary>
    /// What the stage ended with (score, lives, bombs, power ...), to carry into the next one: <c>StartStage(next, carry: run.EndState)</c>.
    /// It stays after the stage is torn down. Throws an <see cref="InvalidOperationException"/> while the stage still goes on.
    /// </summary>
    /// <exception cref="InvalidOperationException">The stage has not ended yet.</exception>
    public StageState EndState =>
        _endState ?? throw new InvalidOperationException("The stage has not ended yet: it has no end state.");

    // What the rules ask for (script_core/StageRules.hpp)
    private enum StageAction
    {
        Nothing,
        RunFrame,
        CutScript,
        TearDown,
    }

    /// <summary>Lets an <c>async DanmakuTask</c> wait for the stage's end: <c>StageResult result = await StartStage(...);</c>.</summary>
    public ResultAwaiter<StageResult> GetAwaiter() => new(Wait.Until(() => IsFinished), () => Result);

    /// <summary>Wipe the native stage (every object, shot, the player ...) the moment the run ends, or fails to start - what a package script needs between stages.</summary>
    internal bool ResetStageOnFinish { get; }

    /// <summary>How many frames the stage goes on after the player lost the last life (0, the default: it ends at once and the stage
    /// script's tasks are cut). With a delay the script goes on, and can close the stage itself. <see cref="Stage.GameOverDelay"/> sets
    /// it from the stage.</summary>
    internal int GameOverDelay
    {
        get;
        set
        {
            field = value;
            Stg_Run_SetGameOverDelay(_run, value);
        }
    }

    /// <summary>StartSlow / StopSlow: the stage advances <paramref name="fps"/> frames of every 60, until it ends (a continue goes on at
    /// the normal speed).</summary>
    internal void SetSlow(int fps) => Stg_Run_SetSlow(_run, fps);

    /// <summary>True while the stage has ended but is held on screen (see <see cref="DanmakufuScript.StartStage"/>), until
    /// <see cref="Close"/> or <see cref="Continue"/>.</summary>
    public bool IsHeld { get; private set; }

    /// <summary>How many times the stage was continued.</summary>
    public int Continues { get; private set; }

    /// <summary>
    /// While paused nothing of the stage advances, native objects included (the old <c>PauseStageScene</c>): a package pauses the
    /// stage it started and runs its own menu meanwhile (<see cref="PauseScreen.Show"/>). A stage that plays back a replay, or that has
    /// ended, cannot be paused.
    /// </summary>
    public bool Paused
    {
        get => _run != 0 && Stg_Run_IsPaused(_run) != 0;
        set => Stg_Run_SetPaused(_run, value ? 1 : 0);
    }

    private readonly StageReplay? _replay;

    /// <summary>The stage running now (one runs at a time), for what its scripts keep in its replay.</summary>
    internal static StageRun? Active { get; private set; }

    // The run whose start holds the transition picture on screen, until that stage has something to show. Only it may release the
    // picture: a stage that ends early must not take away the one held for the stage after it.
    private static StageRun? _transitionOwner;
    private int _transitionFade;

    /// <summary>Holds the picture on screen for the stage about to start (<see cref="OwnTransition"/>), whoever held it before.</summary>
    internal static void HoldTransition(TransitionArea area)
    {
        Transition.Hold(area);
        _transitionOwner = null;
    }

    internal void OwnTransition(int fadeFrames)
    {
        _transitionFade = fadeFrames;
        _transitionOwner = this;
    }

    /// <summary>Fades out the picture held for this stage; nothing if it was released already, or is held for another one.</summary>
    internal void ReleaseTransition()
    {
        if (_transitionOwner != this) return;
        _transitionOwner = null;
        Transition.Release(_transitionFade);
    }

    /// <summary>What the stage records into, or plays back.</summary>
    internal StageReplay? Replay => _replay;

    /// <summary>True while a recorded stage is being played back.</summary>
    public bool IsReplay => _replay is { Playing: true };

    private ScriptLoadContext? _playerContext;

    /// <summary>The chosen player's #ReplayName (what a saved replay shows as the player).</summary>
    public string PlayerReplayName { get; private set; } = "";

    internal StageRun(
        DanmakufuScript script, string scriptDirectory, ScriptAttribute? info, StageReplay? replay = null,
        PlayerChoice? player = null, StageState? carry = null, IEnumerable<string>? carryAreas = null, bool packageHud = false,
        bool resetStageOnFinish = false, bool holdWhenOver = false)
    {
        _replay = replay;
        ResetStageOnFinish = resetStageOnFinish;
        Active = this;
        int previousScope = TrySetWorldScope(1);
        try
        {
            StartRun(replay, $"stage {script.GetType().Name}", holdWhenOver);
            StageState? start = StageState.ForStart(replay, carry);
            StageState.StartAreas(replay, carryAreas);
            _framework.AddNextFrame(DispatchEvents()); // first, so the others see this frame's events handled
            StageFramework.Begin(_framework, info, LoadPlayer(player ?? PlayerChoice.Default), start, packageHud);

            if (script is BossStep step)
            {
                // A Single script is one step of a boss scene (the original wrapped it in System_SingleStage.txt):
                // the scene creates the boss, runs the script as its step and drives the HUD.
                _scene = new BossScene();
                _scene.Add(0, step);
                _framework.AddNextFrame(_scene.Run());
            }
            else
            {
                _script = script;
                script.Attach(_tasks, scriptDirectory);
                TaskManager.RunScriptCode(script.Initialize);
                _tasks.AddNextFrame(script.MainLoop()); // after the tasks Initialize started
            }
        }
        catch
        {
            Release(ResetStageOnFinish); // what it made so far goes with it
            throw;
        }
        finally
        {
            TrySetWorldScope(previousScope);
        }
    }

    /// <summary>
    /// Gives the stage the engine's pause menu on the pause key. Not for a stage that plays back a replay: its frames come from the
    /// recording and cannot be held.
    /// </summary>
    internal void EnablePauseMenu()
    {
        if (!IsReplay) _pause = new PauseController(this);
    }

    /// <summary>One frame: framework (player, HUD) first, then the script - like the original's task priorities.</summary>
    internal void Tick()
    {
        if (IsFinished) return;

        int previousScope = TrySetWorldScope(1);
        try
        {
            TickFrame();
            if (!IsFinished) _pause?.Tick(); // not part of the stage's frames: it runs while the stage is held
        }
        finally
        {
            TrySetWorldScope(previousScope);
        }
    }

    private void TickFrame()
    {
        var action = (StageAction)Stg_Run_BeginFrame(_run, StageFramework.StageClosed ? 1 : 0);
        if (action != StageAction.RunFrame)
        {
            CarryOut(action);
            return;
        }

        _framework.Tick();
        _tasks.Tick();

        // A boss-scene script is over once the scene has played every step; otherwise when MainLoop and every task
        // it (transitively) spawned have all finished.
        bool scriptDone = _scene is not null ? _scene.IsDeleted : _tasks.Count == 0;
        CarryOut((StageAction)Stg_Run_EndFrame(_run, scriptDone ? 1 : 0));
    }

    // Does what the rules asked for, after noting how the stage stands with them now
    private void CarryOut(StageAction action)
    {
        if (_run == 0) return; // (a task of the frame dropped the stage)

        IsHeld = Stg_Run_IsHeld(_run) != 0;
        if (!IsFinished && (StageResult)Stg_Run_GetResult(_run) is var result and not StageResult.Running)
        {
            Result = result;
            _endState = ReadEndState();
            KeepRecording();
            ReleasePause();
        }

        if (action == StageAction.CutScript) _tasks.Clear();
        if (action == StageAction.TearDown) TearDown();
    }

    // What the stage had as it ended, before it was torn down
    private unsafe StageState? ReadEndState()
    {
        long* counts = stackalloc long[3];
        double* values = stackalloc double[6];
        int read = Stg_Run_GetEndState(_run, counts, values);
        if (read == 0) return null;
        return new StageState
        {
            Score = counts[0],
            Graze = counts[1],
            Point = counts[2],
            Life = values[0],
            Spell = values[1],
            Power = values[2],
            DeathbombFrames = (int)values[3],
            X = read == 2 ? (float)values[4] : null,
            Y = read == 2 ? (float)values[5] : null,
        };
    }

    // A recorded stage has ended: what was pressed and how it went (a continued one stopped recording at its first game over)
    private void KeepRecording()
    {
        if (_replay is null or { Playing: true } or { IsContinued: true }) return;
        _replay.Keys = ReplayInput.Recorded();
        _replay.Programs = ReplayInput.RecordedPrograms();
        _replay.Score = Stage.Score;
    }

    // The pause menu coming up or going away
    internal void NotifyPause(bool entered)
    {
        if (entered) Events.PauseEnter.Fire();
        else Events.PauseLeave.Fire();
    }

    // Fires the signals of the native stage's events (hits, grazes, items, bombs ...). It is a task of the framework, so a task a
    // listener adds (to its own script) starts at once, as one started by an event of the original did.
    private IEnumerable<Yield> DispatchEvents()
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
                    Events.Fire(buffer[i]);
                }
            } while (count == buffer.Length);
            yield return Wait.Frame;
        }
    }

    // Starts the engine's side of the run, and with it the replay: it records from this very frame on, or restores the recorded seed and
    // feeds the recorded keys.
    private unsafe void StartRun(StageReplay? replay, string stageName, bool holdWhenOver)
    {
        // A replay whose bullet programs changed would drift: refused before anything starts
        bool plays = replay is { IsRecorded: true };
        if (plays && !ReplayInput.CheckPrograms(replay!, stageName))
            throw new InvalidOperationException($"The replay of {stageName} cannot be played: a bullet program it was recorded with has changed (see the log).");

        int mode = replay is null ? 0 : plays ? 2 : 1;
        fixed (uint* keys = replay?.Keys)
            _run = Stg_Run_Create(mode, replay?.Seed ?? 0, keys, replay?.Keys.Length ?? 0, ResetStageOnFinish ? 1 : 0, holdWhenOver ? 1 : 0);

        if (replay is null) return;
        if (plays) replay.Playing = true;
        else replay.Seed = Stage.RandSeed;
    }

    // The player script lives in its own collectible context, like every script, and goes away with the stage
    private PlayerScript LoadPlayer(PlayerChoice choice)
    {
        string path = Path.GetFullPath(choice.AssemblyPath);
        if (ApiVersion.Check(path) is { Length: > 0 } why)
            throw new InvalidOperationException($"The player '{Path.GetFileName(path)}' cannot run: {why}.");
        _playerContext = new ScriptLoadContext(path);

        Type? type = _playerContext.LoadScriptAssembly(path).GetType(choice.TypeName);
        if (type is null || !typeof(PlayerScript).IsAssignableFrom(type))
            throw new InvalidOperationException($"'{choice.TypeName}' in '{choice.AssemblyPath}' is not a player script.");

        PlayerReplayName = type.GetCustomAttributes(typeof(ScriptAttribute), false)
            is [ScriptAttribute { ReplayName.Length: > 0 } attribute, ..] ? attribute.ReplayName : type.Name;

        return (PlayerScript)Activator.CreateInstance(type)!;
    }

    private void ReleasePause()
    {
        _pause?.Release();
        _pause = null;
    }

    private void UnloadPlayer()
    {
        _playerContext?.Retire();
        _playerContext = null;
    }

    /// <summary>Ends the stage right now (the old <c>TerminateStageScene</c>), and tears it down, held or not.</summary>
    public void Terminate()
    {
        Events.ThrowIfDeciding();
        CarryOut((StageAction)Stg_Run_Terminate(_run));
    }

    /// <summary>Tears a held stage down, as an ending stage that is not held is: its scripts stop, and its objects, shots and player
    /// go. Nothing for a stage that is not held.</summary>
    public void Close()
    {
        if (!IsHeld) return;
        Events.ThrowIfDeciding();
        CarryOut((StageAction)Stg_Run_Close(_run));
    }

    /// <summary>
    /// A continue: a held stage that ended because the player was out goes on from where it stopped, the player back with
    /// <paramref name="lives"/>, as if it had never ended (<see cref="Result"/> is <see cref="StageResult.Running"/> again). False when
    /// it cannot be continued: not held, not a player-out end, or a stage playing back a replay. A stage being recorded is marked
    /// continued (<see cref="StageReplay.IsContinued"/>): what follows is not in its keys, so a replay file holding it cannot be saved.
    /// </summary>
    public bool Continue(double lives)
    {
        if (Stg_Run_Continue(_run, lives) == 0) return false;

        IsHeld = false;
        Result = StageResult.Running;
        _endState = null;
        Continues++;
        if (_replay is not null) _replay.IsContinued = true; // its keys stopped at the game over
        return true;
    }

    private void TearDown()
    {
        ReleaseTransition(); // (it ended before it had anything to show)
        if (Active == this) Active = null;
        _tasks.Clear();
        _framework.Clear();
        StageFramework.End();
        UnloadPlayer();
        if (ResetStageOnFinish) Stage.Reset();
        DestroyRun();
    }

    private void DestroyRun()
    {
        Stg_Run_Destroy(_run);
        _run = 0;
    }

    /// <summary>Stops everything without a result - the scheduler dropping a script mid-stage.</summary>
    internal void Release(bool resetStage)
    {
        if (_run != 0)
        {
            // (a held stage was never torn down: it is now, as Close would)
            if (Stg_Run_BeginRelease(_run) != 0) resetStage = true;
            if (!IsFinished) _endState = ReadEndState();
            IsHeld = false;
        }
        if (Active == this) Active = null;
        ReleasePause();
        _tasks.Clear();
        _framework.Clear();
        StageFramework.End();
        UnloadPlayer();
        if (_run != 0)
        {
            Stg_Run_EndRelease(_run);
            DestroyRun();
        }
        if (Result == StageResult.Running) Result = StageResult.BrokenOff;
        if (resetStage) Stage.Reset();
    }
}
