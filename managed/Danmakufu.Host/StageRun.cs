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
    private int _endFrames = -1;
    private int _frames;
    private PauseController? _pause; // the pause key's menu (stages run from the script list), ticked even while the stage is held
    private bool _held; // paused
    private bool _heldOver; // ended, and held until Close (HoldWhenOver)
    private int _outFrames;
    private bool _skippingSlowFrame; // what the native stage was last told (StartSlow)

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

    /// <summary>Lets an <c>async DanmakuTask</c> wait for the stage's end: <c>StageResult result = await StartStage(...);</c>.</summary>
    public ResultAwaiter<StageResult> GetAwaiter() => new(Wait.Until(() => IsFinished), () => Result);

    /// <summary>Wipe the native stage (every object, shot, the player ...) the moment the run ends, or fails to start - what a package script needs between stages.</summary>
    internal bool ResetStageOnFinish { get; }

    /// <summary>
    /// Hold the stage when it ends instead of tearing it down: it has its <see cref="Result"/>, but it stays frozen on screen (objects,
    /// shots, the player, the HUD) until <see cref="Close"/>, so a package can show its game over, continue or stage clear screen over
    /// it. A stage whose player goes out ends at once, its script's tasks as they are, so <see cref="Continue"/> carries on from there.
    /// Set through <see cref="DanmakufuScript.StartStage"/>.
    /// </summary>
    internal bool HoldWhenOver { get; init; }

    /// <summary>How many frames the stage goes on after the player lost the last life (0, the default: it ends at once and the stage
    /// script's tasks are cut). With a delay the script goes on, and can close the stage itself. <see cref="Stage.GameOverDelay"/> sets
    /// it from the stage.</summary>
    internal int GameOverDelay { get; set; }

    /// <summary>True while the stage has ended but is held on screen (see <see cref="DanmakufuScript.StartStage"/>), until
    /// <see cref="Close"/> or <see cref="Continue"/>.</summary>
    public bool IsHeld => _heldOver;

    /// <summary>How many times the stage was continued.</summary>
    public int Continues { get; private set; }

    /// <summary>
    /// While paused nothing of the stage advances, native objects included (the old <c>PauseStageScene</c>): a package pauses the
    /// stage it started and runs its own menu meanwhile (<see cref="PauseScreen.Show"/>). A stage that plays back a replay, or that has
    /// ended, cannot be paused.
    /// </summary>
    public bool Paused
    {
        get => _held;
        set
        {
            if (value && (IsFinished || IsReplay)) return;
            if (_heldOver) return;
            Hold(value);
        }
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
        bool resetStageOnFinish = false)
    {
        _replay = replay;
        ResetStageOnFinish = resetStageOnFinish;
        Active = this;
        int previousScope = TrySetWorldScope(1);
        try
        {
            if (replay is not null) StartReplay(replay, $"stage {script.GetType().Name}");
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

    /// <summary>Holds the stage (nothing of it advances, native objects included) or lets it go on - what the pause menu does.</summary>
    internal void Hold(bool held)
    {
        _held = held;
        Stg_SetPaused(held ? 1 : 0);
    }

    /// <summary>One frame: framework (player, HUD) first, then the script - like the original's task priorities.</summary>
    internal void Tick()
    {
        if (IsFinished) return;

        int previousScope = TrySetWorldScope(1);
        try
        {
            if (!_held && !SkipSlowFrame()) TickFrame();
            if (!IsFinished) _pause?.Tick(); // not part of the stage's frames: it runs while the stage is held
        }
        finally
        {
            TrySetWorldScope(previousScope);
        }
    }

    // StartSlow: on a skipped frame neither the native stage nor any script of the stage runs. (The engine still reads the keys.)
    private bool SkipSlowFrame()
    {
        bool skip = StageFramework.Slow.NextFrameIsSkipped();
        SetSlowSkip(skip);
        return skip;
    }

    private void SetSlowSkip(bool skip)
    {
        if (skip == _skippingSlowFrame) return;
        _skippingSlowFrame = skip;
        Stg_SetSlowSkip(skip ? 1 : 0);
    }

    private void TickFrame()
    {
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
            ScriptLog.Info("[StageRun] all tasks finished");
            _endFrames = 0;
        }

        bool playerOut = StageFramework.PlayerIsOut;
        if (playerOut && GameOverDelay > 0)
        {
            // Game over with a delay: the stage and its script go on for a while (the script ends the stage when it has shown what it wants)
            if (_outFrames == 0) ScriptLog.Info($"[StageRun] player is out, the stage goes on for {GameOverDelay} frames");
            if (++_outFrames >= GameOverDelay) Finish(StageResult.PlayerDown);
            return;
        }
        if (playerOut && HoldWhenOver)
        {
            // Held at once, the script's tasks as they are: a continue carries on from this very frame
            Finish(StageResult.PlayerDown);
            return;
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
            ScriptLog.Info("[StageRun] player is out");
            _tasks.Clear();
            _endFrames = 0;
        }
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

    // Record from this very frame on, or restore the recorded seed and feed the recorded keys. Either way the keys read as
    // free until the first stage frame, so the start does not depend on what the player was holding.
    private static void StartReplay(StageReplay replay, string stageName)
    {
        if (replay.IsRecorded)
        {
            // A replay whose bullet programs changed would drift: refused before anything starts
            if (!ReplayInput.CheckPrograms(replay, stageName))
                throw new InvalidOperationException($"The replay of {stageName} cannot be played: a bullet program it was recorded with has changed (see the log).");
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
        if (_held) Hold(false); // a held native stage would stay frozen for whatever runs next
        SetSlowSkip(false); // likewise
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
        if (_heldOver)
        {
            Close();
            return;
        }
        if (!IsFinished) Finish(StageResult.BrokenOff, hold: false); // an end asked for is not held
    }

    /// <summary>Tears a held stage down, as an ending stage that is not held is: its scripts stop, and its objects, shots and player
    /// go. Nothing for a stage that is not held.</summary>
    public void Close()
    {
        if (!_heldOver) return;
        Events.ThrowIfDeciding();
        _heldOver = false;
        Stg_SetPaused(0);
        TearDown();
    }

    /// <summary>
    /// A continue: a held stage that ended because the player was out goes on from where it stopped, the player back with
    /// <paramref name="lives"/>, as if it had never ended (<see cref="Result"/> is <see cref="StageResult.Running"/> again). False when
    /// it cannot be continued: not held, not a player-out end, or a stage playing back a replay. A stage being recorded is marked
    /// continued (<see cref="StageReplay.IsContinued"/>): what follows is not in its keys, so a replay file holding it cannot be saved.
    /// </summary>
    public bool Continue(double lives)
    {
        if (!_heldOver || Result != StageResult.PlayerDown || IsReplay) return false;
        if (StageFramework.Player is not { } player || Stg_Player_Continue(player.Player.Handle, lives) == 0) return false;

        ScriptLog.Info($"[StageRun] continued at frame {_frames} with {lives} lives");
        _heldOver = false;
        Result = StageResult.Running;
        _endState = null;
        _endFrames = -1;
        _outFrames = 0;
        Continues++;
        if (_replay is not null) _replay.IsContinued = true; // its keys stopped at the game over
        Stg_SetPaused(0);
        return true;
    }

    private void Finish(StageResult result) => Finish(result, HoldWhenOver);

    private void Finish(StageResult result, bool hold)
    {
        Result = result;
        _endState = StageState.Current(); // before the stage is torn down
        StageTrace.Active?.Complete(result); // before the stage state is torn down
        ScriptLog.Info($"[StageRun] finished: {result}, frame {_frames}, score {Stage.Score}, graze {Stage.Graze}{(IsReplay ? " (replay)" : "")}");
        if (_replay is not null && !_replay.IsContinued) // (a continued one stopped recording at its first game over)
        {
            if (!_replay.Playing) // a recording: keep what was pressed and how it ended
            {
                _replay.Keys = ReplayInput.Recorded();
                _replay.Programs = ReplayInput.RecordedPrograms();
                _replay.Score = Stage.Score;
            }
            ReplayInput.Stop();
        }
        ReleasePause();
        if (hold)
        {
            // Held: frozen with everything on screen, until Close (or a continue)
            _heldOver = true;
            Stg_SetPaused(1);
            return;
        }
        TearDown();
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
    }

    /// <summary>Stops everything without a result - the scheduler dropping a script mid-stage.</summary>
    internal void Release(bool resetStage)
    {
        if (_heldOver)
        {
            // a held stage was never torn down: it is now, as Close would
            _heldOver = false;
            Stg_SetPaused(0);
            resetStage = resetStage || ResetStageOnFinish;
        }
        if (!IsFinished) _endState = StageState.Current();
        if (Active == this) Active = null;
        ReleasePause();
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
