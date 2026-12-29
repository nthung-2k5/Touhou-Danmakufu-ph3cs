# Scripts and tasks (C#)

How a C# script is declared, and how it does things over time. The objects it works with are in [The stage](the-stage.md); every
member is in the [API reference](api/README.md).

## A script

```csharp
using Danmakufu.Host;

[Script(ScriptType.Single, Title = "Hello", Text = "Waits, then loops", Stage = false)]
public sealed class Hello : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Frames(60);          // 60 frames from now
        AddTask(Blink());                      // a task of its own: it runs at once up to its first wait, then here carries on
        while (true) yield return Wait.Frame;  // the old language's `yield;`
    }

    private bool _go;

    private IEnumerable<Yield> Blink()
    {
        yield return Wait.Until(() => _go);    // when a condition holds
        yield return Wait.Frames(10);
    }
}
```

`[Script(...)]` is read from the assembly's metadata without loading it, which is how the script list is built. It takes the kind
(`ScriptType.Single`, `Plural`, `Stage`, `Package`, `Player`) and `Title`, `Text`, `Image`, `Id`, `ReplayName`, `Background`, `System`,
`Players`, `Hidden` and `CustomHud`. `Hidden = true` keeps a script off the script-select screen (a stage a package plays needs no
`[Script]` at all): it still runs when something starts it, and a hidden player is still offered by a stage that names it in `Players`.
`Stage` defaults to `true`: the engine then runs the script as a stage, with the default player, the HUD and a
key recording around it (which is what the end screen saves a replay from). `Stage = false` is for packages and scripts that only draw.
`CustomHud = true` (Luau's `--@customHud true`) leaves the HUD to the stage: the frame artwork, the counters, the boss life bar, timer
and spell-bonus text are not drawn. `Stage.Score`, `Stage.Graze`, `Player.Current` and
`BossScene.Current` give what to show, and `Stage.Frame` moves the playfield. A package can have
[one HUD for all its stages](#one-hud-for-every-stage) instead.

A script derives from `DanmakufuScript` (`Initialize`, then `MainLoop`, a task after the ones `Initialize` started), or from one of
the classes the stage framework builds on it: `BossStep` for one attack or spell card, `Scene<T>` for a part of the game with a
result, `PlayerScript` for a player. `ScriptDirectory` is the folder of the script's DLL ([Assets](getting-started.md#assets));
`CloseScript()` ends the script.

## Tasks and `Yield`

A task is an iterator method returning `IEnumerable<Yield>`. What it yields says how it wants to be resumed, and `Yield` is a C# 15
**union** of the possible answers, so the scheduler's `switch` over it is checked by the compiler:

| `yield return` | resumes |
| --- | --- |
| `Wait.Frame` | next frame |
| `Wait.Frames(n)` | `n` frames from now (`n <= 0` does not wait) |
| `Wait.Until(() => ...)` | the first frame the condition holds (it is checked right away, then once per frame) |
| another routine, e.g. `Shoot()` | when that routine has ended, as part of the same task |
| `Wait.All(a, b, ...)` | when every one of them has ended |
| `Wait.Any(a, b, ...)` | when the first of them has ended; the others are stopped |

Tasks run in creation order every frame. A task added by script code starts at once, as every task call did in the original: it
runs up to its first wait inside `AddTask`, then the code that added it carries on, the same frame; from the next frame it takes its
turn after the tasks that were there before it. Script code is a task, an event listener, `Initialize`, and a player's `Create` and
`Run`. One that ends or fails before its first wait is done when `AddTask` returns (a failure is logged and does not stop the code
that added it). Its first step runs before `AddTask` has handed back the handle: a task that needs its own handle at once uses
`TaskHandle.Current`. Only what the engine adds itself (a main loop, a started script, scene or stage) waits for the next frame;
`MainLoop` first runs on the first frame, after the tasks `Initialize` started. A script is over when its main loop and every task it
started have ended. Adding a case to `Yield` makes every `switch` that forgets it fail to build (`CS8509` is an error in
`Danmakufu.Host.csproj`).

### Waiting for several things

The branches of `Wait.All` and `Wait.Any` are anything a task can yield, routines and waits alike:

```csharp
yield return Wait.All(MoveIn(), FadeIn());               // both, side by side

var winner = new Result<int>();                          // optional: which branch ended
yield return Wait.Any(winner,
    Attack(),                                            // 0: the pattern runs out,
    Wait.Until(() => Boss.Life <= 0),                    // 1: the boss goes down,
    Wait.Frames(600));                                   // 2: or ten seconds pass
```

- The branches start at once and are part of the task that yields them: stopping that task stops them, and an exception in one ends the
  task and stops the others. Each frame they run in the order listed.
- When a branch of `Wait.Any` ends, the others are stopped **right then**, running their `using` and `finally` blocks, and the task
  carries on in the same frame. If two would end in the same frame the one listed first wins, and the branches after the winner do not
  run that frame: a condition that already holds, listed first, means the later ones never start.
- `Wait.All()` of nothing does not wait; `Wait.Any()` of nothing is an error.
- Only what a branch owns is stopped. A task a branch started with `AddTask` carries on.

### Stopping one task

`AddTask` returns a `TaskHandle` (ignore it if you do not need it). `CloseScript()` still ends the whole script.

```csharp
TaskHandle aim = AddTask(AimAtPlayer());
yield return Wait.Frames(120);
aim.Stop();                                  // its using/finally blocks run now
yield return Wait.Until(() => aim.IsDone);   // (already true here) ended, stopped or failed
```

Stopping another task ends it at once. A task that stops **itself** goes on to its next `yield` and ends there.

`RequestStop()` asks instead, as C++'s `std::jthread::request_stop` does: nothing is cut off. The task reads `StopRequested` (or waits for
`WhenStopRequested`) and ends in its own way; a task that never looks goes on, and `Stop()` is still there for that.

```csharp
attack.RequestStop();                                   // finish what you are doing
yield return Wait.Any(Wait.Until(() => attack.IsDone), Wait.Frames(120));
attack.Stop();                                          // (does nothing if it has ended)

private async DanmakuTask Attack()
{
    TaskHandle self = TaskHandle.Current;
    while (!self.StopRequested)
    {
        FireRing();
        await Wait.Any(Wait.Frames(30), self.WhenStopRequested);   // sleeps until the next ring or the request
    }
    await sprite.TweenAlpha(0, 20);                     // winds down in its own way
}
```

The branches of its `Wait.All` and `Wait.Any` are asked with it; tasks that belong to it (`owner: TaskHandle.Current`) are not, and end
when it ends. A repeating tween asked to stop finishes the round it is on. (`TaskManager.StopAllAtEndOfTick()`, which `CloseScript` uses,
is a stop, not a request.)

### Tasks that belong to an object

`AddTask(routine, owner: obj)` makes a task that **belongs to** an object: an enemy, a shot, a sprite, a text, or any
`ITaskOwner` of your own (one `IsDeleted` property). It ends at the wait it is in once the object is deleted, and so does every task it
adds. Inside a task, `yield return obj.OwnTask();` hands the running task to `obj` from there on
(it ends right there if `obj` is already gone). No more `while (!Boss.IsDeleted)` loops or `if (shot.IsDeleted) break;`:

```csharp
AddTask(Attack(), owner: Boss);              // Attack and the shot tasks it adds end with the boss

private IEnumerable<Yield> Ball(Shot ball)
{
    yield return Wait.Frames(60);
    yield return ball.OwnTask();             // from here on, only while the ball exists
    while (true) { /* ... */ yield return Wait.Frame; }
}

AddTask(Pulse(title), owner: title);         // a sprite's animation stops when whatever deletes the sprite does
```

The other way round, a task that makes a sprite for itself deletes it with `using var sprite = new Sprite2D();`.

A task is an owner too: `TaskHandle.Current` is the running task, and a task added with `owner: TaskHandle.Current` ends at the wait it is
in once the task that added it has ended, whether it ran to its end, was stopped or lost its own owner. So do the tasks it adds and the
signal connections given it as their owner. Without it, an added task is a task of its own and carries on. (Inside `Wait.All` or
`Wait.Any`, the running task is the branch.)

```csharp
private IEnumerable<Yield> Attack()
{
    AddTask(Aim(), owner: TaskHandle.Current);   // stops when Attack does
    for (int i = 0; i < 5; i++) { FireRing(); yield return Wait.Frames(30); }
}
```

A task added **without** an owner takes the owner of the task that adds it: the helpers of an attack that belongs to the boss end with
the boss, with nothing to write. For one that should outlive whoever started it, such as a score popup after an enemy dies, give it
`TaskOwner.None`: it belongs to nothing, runs until it finishes, is stopped or the script ends, and so do the tasks it adds.

```csharp
AddTask(Burst());                                  // the boss's, like the attack that adds it
AddTask(ScorePopup(x, y), owner: TaskOwner.None);  // nobody's: it stays after the boss is gone
```

`TaskOwner.Until(condition)` is an owner that is gone once the condition holds, and stays gone:
`AddTask(Phase1(), owner: TaskOwner.Until(() => Boss.Life < 1000));`. It is asked once a frame for each task that belongs to it, so keep
it cheap.

`Boss.MoveTo(x, y, frames)` returns a wait of those frames (`yield return Boss.MoveTo(cx, 60, 60);`), and `obj.Deleted` and
`enemy.Defeated` (life down to 0, or deleted) are waits too, for `Wait.Any`. Any other path is a `Motion` given with `obj.Move(motion)`:
it replaces how the object moved (and any changes still to come), starts at once and returns a wait until its last change
(`yield return enemy.Move(Motion.Linear(2, 90).After(60, Motion.Linear(0)));`). An enemy moves by it exactly as a bullet fired with it
([Firing bullets](the-stage.md#firing-bullets)).

### Tweens

A tween changes a value from where it is to a target over a number of frames, along an easing curve (`Ease`). It is a routine, so it
is awaited, yielded, given to `AddTask` or `Wait.All` like any other:

```csharp
await title.TweenAlpha(0, 30, Ease.OutCubic);                           // part of this task: carries on once it is done
title.TweenScale(new(1.1f, 1.1f), 15).Repeat(-1).Yoyo().Start();      // a pulse: a task of its own that belongs to title
await Wait.All(title.TweenAlpha(255, 20), title.TweenPosition(new(192, 100), 40, Ease.InOutSine));
await Boss.TweenAlpha(128, 30);                                          // a stage object's looks
TaskHandle fadeIn = Tween.Value(0f, 1f, 60, v => volume = v).Start();
```

- Drawn objects have `TweenAlpha`, `TweenColor`, `TweenScale`, `TweenPosition`, `TweenAngle`, `TweenAngleZ` and `TweenDrawOrder`, a
  `Text` also `TweenFontColorTop` and `TweenFontColorBottom`. Stage objects have `TweenAlpha`, `TweenColor`, `TweenScale` and
  `TweenAngleZ` (they move by `MoveTo` and `Move`). `TweenPosition` and `TweenScale` take a `Vector2` on the objects drawn in 2D and a
  `Vector3` on the ones in the 3D scene, like their `Position` and `Scale`. `Tween.Value(from, to, frames, setter)` works on a `float`, `double`, `int`,
  `Vector2/3/4`, `Rgb`, `Rgba` or `RectF`; whole numbers and colours are rounded (half to even).
- Over `frames` frames the value is `from + (to - from) * ease(k / frames)` for k = 1 .. frames, exactly the target on the last one.
  The first step is made when the tween starts running, which is at once both when it is yielded and when `AddTask` or `Start()`
  runs it as a task of its own (from a task).
  0 frames or fewer set the target at once.
- `Delay(frames)`, `Repeat(times)` (-1: for ever), `Yoyo()` and `From(start)` give a new tween; the one they were called on stays as it
  was (so `fade.Delay(10);` on its own does nothing, and the analyzer says so). `Start()` runs a tween as a task of its own in the
  scheduler of the running task and returns its `TaskHandle`; it throws outside a task.
- The start is read when the tween starts, so a tween started while another runs carries on from where that one is. A newer tween of
  the same property of the same object takes it over: the older one stops changing it. A tween of an object ends when the object is
  deleted (whoever runs it); a value tween started with `Start(owner)` belongs to that owner. Stopping a tween leaves the value as it is.
- The curves: `Ease.Linear`, `Smooth`, `Smoother`, and `In`, `Out` and `InOut` of `Quad`, `Cubic`, `Quart`, `Quint`, `Sine`, `Expo`,
  `Circ`, `Back`, `Elastic` and `Bounce` (`Ease.OutBack`, `Ease.InOutSine` ...); any `t => ...` is a curve too.
  `Ease.From(LerpType.Smooth)` is the curve `MoveTo` uses for that type. Luau's `@std/tween` and `@std/ease` are the same, frame for
  frame.

### Getting an answer from a routine

An iterator cannot return a value, so give the routine a `Result<T>` to leave it in:

```csharp
var choice = new Result<int>();
yield return Menu(choice);
if (choice.Value == 2) CloseScript();

private IEnumerable<Yield> Menu(Result<int> choice)
{
    /* ... wait for the player ... */
    choice.Set(picked);
}
```

Reading `Value` throws if nothing was set, for instance because the routine lost a `Wait.Any`; check `HasValue`, or use
`ValueOr(fallback)`. Make a new `Result` for each call.

## Async routines: `await` and return values

A routine can also be an `async` method returning `DanmakuTask` (or `DanmakuTask<T>` for a result). `await` takes the place of
`yield return`, and every wait above can be awaited:

```csharp
protected override async DanmakuTask Work()
{
    await Boss.MoveTo(cx, 60, 60);
    while (true)
    {
        await Wait.Frames(90);
        AddTask(BigBall(0, 135));              // a task of its own
        int hits = await Volley(12);           // part of this task, with its result
    }
}

private async DanmakuTask<int> Volley(int n) { /* ... */ return hits; }
```

- It runs on the script's tasks, a frame at a time, on the engine's thread: no thread pool, no `SynchronizationContext`. It is **cold**:
  calling the method runs nothing; its code starts when a task runs it (`AddTask`, `await`, or `yield return` from an iterator).
  Frame for frame it does what the same iterator would (the C# ExRumia steps are written this way, with the same replay report).
- What can be awaited: any `Yield` (`Wait.Frame`, `Wait.Frames`, `Wait.Until`, `Wait.All`, `Wait.Any`, `obj.MoveTo(...)`,
  `obj.OwnTask()`, `enemy.Defeated` ...), an iterator routine, another `DanmakuTask`, and a signal, for its value
  (`var (shot, x, y) = await Events.Graze;`). Awaiting a `System.Threading.Tasks.Task` throws.
- An awaited `DanmakuTask` that has not started runs as part of the awaiting task; one already running on its own is waited for.
- A stopped task (its owner deleted, `TaskHandle.Stop()`, the script closed) is stopped at the `await` it waits in: that await throws a
  `TaskStoppedException`, so `finally` and `using` blocks run. Do not catch it. An exception reaches the task that awaits; nothing
  awaiting, it ends the task and is logged, as with an iterator.
- A `DanmakuTask` runs once. A method overriding `IEnumerable<Yield> MainLoop()` (or a boss step's routine) may return `DanmakuTask`.
- A wait used without awaiting it, such as a move that should only start, gets a `CS4014` warning: write `_ = Boss.MoveTo(...);`.
- `AddTask` also takes an async lambda, which is then a `DanmakuTask`:
  `AddTask(async () => { await title.TweenAlpha(0, 10); title.Delete(); }, owner: title);`. A listener that should wait starts one,
  `hit.Connect(() => AddTask(async () => { await Wait.Frames(10); Flash(); }));`: an async lambda given to the listener itself would be
  `async void`, which carries on outside the frame (the analyzer reports it). A lambda that returns a value needs a method or local
  function returning `DanmakuTask<T>`.

## Scenes: one tree with typed results

A `Scene<T>` is a script whose main loop is `async DanmakuTask<T> Play()`: a part of the game that runs on tasks of its own and ends with
a result. `StartScene` runs one alongside the script (as `StartScript` does) and returns a `SceneRun<T>` to await, ask (`IsDone`,
`Result`) or `Close()`; `PlayScene` plays one to its end:

```csharp
public sealed class ExRumiaPlural : Scene<IReadOnlyList<StepResult>>
{
    protected override DanmakuTask<IReadOnlyList<StepResult>> Play() => BossScene.Fight(new ExRumia01(), new ExRumiaSpell01());
}

var fight = StartScene(new ExRumiaPlural());           // in the stage
await Wait.Until(() => fight.IsDone || Player.Current!.State == PlayerState.End);
IReadOnlyList<StepResult> results = await PlayScene(new ExRumiaPlural());   // or wait for the result
StageResult result = await StartStage(new MyStage(), replay);               // a stage run is awaited for its result too
```

The scene is over once `Play` has returned and every task it added has ended; closing it, or stopping the task that started it, stops
them all at once. Like `StartScript` (and unlike `AddTask`), it first runs next frame. `BossScene.Fight(steps)` plays a boss fight and returns one
`StepResult(Step, Spell, Captured, Bonus)` per step. The ExRumia package awaits its screens for their choices instead of leaving them
in fields.

The engine draws no magic circle under a spell card's boss: that is the script's. The `plural` template and the ExRumia scripts have the
original's in a file of their own, `MagicCircle.cs`, to copy, change or leave out. A step starts it in `Initialize` with
`AddTask(MagicCircle.Run(Scene))` and waits until that task is done before `CloseScript()`, so that its animation is not cut off. For
other effects there are the step's `OnSpellStarted`, `OnSpellGained` and `OnStepEnded`, and the events of the same names on the scene.

A package plays stages with `StartStage(script, replay, player)`, which returns a `StageRun` (`IsFinished`, `Result`, `IsReplay`,
`Terminate()`; awaitable for its `StageResult`). One stage runs at a time.

The package pauses the stage it started and shows the engine's pause screen itself:

```csharp
run.Paused = true;                                   // refused for a replay being played back
PauseChoice choice = await PauseScreen.Show();       // Resume, End or Retry
if (choice == PauseChoice.Resume) run.Paused = false; else run.Terminate();
```

A game over, continue or stage clear screen runs over the frozen stage. With `StartStage(..., holdWhenOver: true)` an ended stage
is held instead of being torn down. It keeps its `Result`, but stays frozen on screen with its objects, shots, player and HUD until
`run.Close()`. A stage whose player goes out is held at once. A cleared one is held after its 300 frames.

```csharp
StageRun run = StartStage(new MyStage(), replay, holdWhenOver: true);
StageResult result = await run;
// (GameOverScreen: the package's own)
if (result == StageResult.PlayerDown && await GameOverScreen() == Choice.Continue && run.Continue(lives: 3))
    result = await run;                              // the same stage goes on from where it stopped
run.Close();                                         // now its objects go; the next StartStage also closes a held one
```

`Continue` returns false for a stage played back from a replay, or one that did not end with the player out. `IsHeld` and
`Continues` say where it is. A continue is not recorded: the stage's replay is marked `IsContinued`, and `ReplayFile.Save` refuses
a file holding it (`CanSave` says so first; `ReplayScenes.Save` shows nothing). `Stage.GameOverDelay`, set by the stage, keeps it
running that many frames after the player goes out, before it ends or is held.

Every stage starts afresh: score 0, and the lives, bombs and place the player script gives. To go on from the stage before, carry its end over:

```csharp
StageRun first = StartStage(new Stage1(), replay1);
await first;
StageRun second = StartStage(new Stage2(), replay2, carry: first.EndState);
```

`EndState` is a `StageState`: `Score`, `Graze`, `Point`, `Life`, `Spell`, `Power`, `DeathbombFrames` and the player's `X`
and `Y`, as they were when the stage ended
(it throws before that). It stays available once the run is closed, so a retry of the second stage carries the same one again. Change some
of it with `first.EndState with { Life = 3 }`, or make one for a practice mode (`new StageState { Power = 4 }`; what you leave out is 0,
2 lives, 3 bombs, power 1, 15 frames, and the player script's own starting place). A stage the player lost ends with `Life` below 0: set it before carrying that on.

A recording keeps what its stage started with (`StageReplay.Start`), so it plays back the same, even alone; `carry` is not used then.
`StageReplay.Score` goes on from the score carried in: add up `EarnedScore` for a run's total. Set `X` and `Y` to null
before carrying a state on to start the player in its usual place.

Values of your own that go from stage to stage (a gauge, collected items) live in `CommonData`, which outlasts every stage. Name their
areas in `carryAreas`, or a replay would start with whatever they hold when it is played:

```csharp
CommonData.Areas["run"].Set("gauge", 0);          // a new game
StageRun run = StartStage(new Stage1(), replay, carryAreas: ["run"]);
```

A recording keeps the named areas as they are when its stage starts, and playing it back puts them back first (it knows which; they stay
like that afterwards). It is separate from `SaveToReplay`, which a stage calls itself.

### One HUD for every stage

A stage gets the default HUD and loses it when it ends. To keep one on screen from stage to stage, give the package its own:

```csharp
[Script(ScriptType.Package, Stage = false)]
public sealed class MyPackage : DanmakufuScript
{
    public MyPackage() => Hud = new MyHud();
    ...
}

public sealed class MyHud : DefaultHud                        // the default HUD with a panel of its own
{
    private Text _text = null!;

    protected override void CreatePanel() =>                  // once
        _text = new Text { DrawLayer = "panel.text", Position = new(428, 48) };

    protected override void UpdatePanel(HudState state) =>    // every frame, after the stage
        _text.Content = $"Score {state.Score}";
}
```

`Hud = new DefaultHud()` keeps the default one. A class derived from `DefaultHud` replaces parts of it: the panel (`CreatePanel`,
`UpdatePanel`) or the boss's life bar, timer and bonus text (`CreateBoss`, `UpdateBoss`, `OnSpellGained`). One derived from `Hud` starts
from nothing, with `Create` and `Update`.

- `HudState` has `Score`, `Graze`, `Point`, `Life`, `Spell`, `Power`, `Boss` (the running `BossScene`, or null), `IsHeld` and `IsPaused`.
- The HUD shows while a stage plays or is held, and hides otherwise. `Visible = false` hides it too, and so does a stage with
  `CustomHud = true`.
- Make objects in `Create` or `CreatePanel`, not in a constructor or a field initializer: only then do they belong to the HUD.
- `AddTask` starts a task that goes on from stage to stage. Listeners of `Events` go with their stage: connect them in `OnStageStarted`.
- A HUD only shows. Changing the stage from it, or using the stage's random numbers, makes replays drift.
- `Hud` is for packages. Setting it in a stage throws.

While this HUD is on screen, the picture of a `transitionFade` covers only the playfield, so the HUD stays live. `transitionArea:
TransitionArea.Screen` covers everything, and `TransitionArea.Frame` always covers only the playfield.

## Cleaning up objects

Everything a script creates stays until it is deleted or the stage ends (then the engine removes it all, the objects of the package that
started the stage included; [preloaded files](the-stage.md#sound) stay), and dropping the C# variable deletes nothing. `obj.Delete()` removes one. The objects a script owns (`Sprite2D`, `Sprite3D`, `SpriteList2D`, `Text`,
`Primitive2D`/`3D`, `Mesh`, `Trajectory3D`, `ParticleList2D`/`3D`) are also `IDisposable` (`Dispose` is `Delete`), so a task can tie an
object to its own life: it is deleted when the task ends, **or when the task is stopped** (`CloseScript()`, the stage closing, the script
unloading), which an explicit `Delete()` at the end of the loop would miss. That goes for every task: a boss step's, those of a script run
with `StartScript`, and those of a stage that a package started. The same is true of any `finally` block; one that throws is logged, and
the others still run.

```csharp
IEnumerable<Yield> Orbit()
{
    using Sprite2D sprite = NewSprite();
    for (int i = 0; i < 150; i++) { /* ... */ yield return Wait.Frame; }
}   // the sprite is gone here, however the task ended
```

Shots, enemies, items, the player and the like are the engine's: they delete themselves (a shot that leaves the screen) and are not
`IDisposable`; use `Delete()` and `IsDeleted` for those. There is no finalizer: letting go of the variable never deletes an object.
