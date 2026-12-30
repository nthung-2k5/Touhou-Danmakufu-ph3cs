---
id: DOC-040
title: "Run, stop and combine tasks"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/tasks-and-frames.md, ../reference/waits.md]
related: [../concepts/object-lifetime.md, ../reference/waits.md]
---

<!-- page: DOC-040 -->
# Run, stop and combine tasks

**Goal:** run several things at once, stop them at the right moment, and get answers back.

**You need** to know [how tasks and frames work](../concepts/tasks-and-frames.md). Every wait is listed in [Waits](../reference/waits.md).

## Start a task

Give a routine to the script. It runs at once up to its first wait; then your code carries on.

C#:

```csharp
public override IEnumerable<Yield> MainLoop()
{
    AddTask(Rings());                       // runs beside this task from now on
    yield return Boss.MoveTo(192, 100, 60);
}

private IEnumerable<Yield> Rings()
{
    while (true)
    {
        Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_RED, Motion.Linear(speed: 2), Shape.Ring(16));
        yield return Wait.Frames(30);
    }
}
```

Luau:

```lua
local function rings()
  while true do
    Shot.fire(boss.x, boss.y, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 16 } })
    task.wait(30)
  end
end

task.spawn(rings)                        -- runs beside this task from now on
Flow.await(boss:moveTo(192, 100, 60))
```

> **Every endless loop needs a wait in it.** A loop without one never gives the frame back. In C# the game hangs. In Luau the task is stopped with an
> error once it has used up its budget for the frame.

`AddTask` returns a `TaskHandle` and `task.spawn` returns the task. Inside the task, `TaskHandle.Current` / `task.current()` gives the same thing.

## Wait for several things

Wait for **all** of them, or for the **first**:

```csharp
yield return Wait.All(Boss.MoveTo(192, 100, 60), title.TweenAlpha(0, 30));   // both, side by side

var winner = new Result<int>();
yield return Wait.Any(winner, Boss.Defeated, Wait.Frames(600));              // the boss is down, or ten seconds passed
if (winner.Value == 0) Stage.AddScore(10000);
```

```lua
local Tween = require("@std/draw/tween")
Flow.all(boss:moveTo(192, 100, 60), Tween.to(title, { alpha = 0 }, 30))   -- both, side by side

local first = Flow.race(boss.defeated, 600)                               -- the boss is down, or ten seconds passed
if first == 1 then Stage.addScore(10000) end
```

C# numbers the branches from 0, Luau from 1. The branches that lose are stopped.

## Stop a task or ask it to stop

**Stop it now.** The task ends at the wait it is in. In C#, its `using` and `finally` blocks run right then:

```csharp
TaskHandle aim = AddTask(Rings());
yield return Wait.Frames(120);
aim.Stop();
```

```lua
local aim = task.spawn(function() while true do yield() end end)
task.wait(120)
aim:cancel()
```

**Ask it to stop**, when it should wind down in its own way. The task has to look for the request:

```csharp
private async DanmakuTask Attack()
{
    TaskHandle self = TaskHandle.Current;
    while (!self.StopRequested)
    {
        Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_RED, Motion.Linear(speed: 2), Shape.Ring(16));
        await Wait.Any(Wait.Frames(30), self.WhenStopRequested);   // until the next ring, or the request
    }
    await Boss.TweenAlpha(0, 20);                                  // winds down
}

private async DanmakuTask Phase()
{
    TaskHandle attack = AddTask(Attack());
    await Wait.Frames(300);
    attack.RequestStop();
    await Wait.Any(Wait.Until(() => attack.IsDone), Wait.Frames(120));
    attack.Stop();                                                 // in case it did not; does nothing if it ended
}
```

```lua
local Tween = require("@std/draw/tween")
local attack = task.spawn(function()
  local me = task.current()
  while not me:stopRequested() do
    Shot.fire(boss.x, boss.y, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 16 } })
    Flow.race(30, me:whenStopRequested())   -- until the next ring, or the request
  end
  Tween.play(boss, { alpha = 0 }, 20)       -- winds down
end)

task.wait(300)
attack:requestStop()
Flow.race(attack, 120)
attack:cancel()                             -- in case it did not; does nothing if it ended
```

`CloseScript()` / `script.close()` ends every task of the script.

## Tie a task to an object or another task

A task that **belongs to** an object ends at its next wait once the object is deleted. You need no `while (!boss.IsDeleted)` loops.

```csharp
AddTask(Attack(), owner: Boss);                   // ends with the boss
AddTask(Aim(), owner: TaskHandle.Current);        // ends with the task that is running now
AddTask(Phase1(), owner: TaskOwner.Until(() => Boss.Life < 1000));   // ends once the boss is below 1000
```

```lua
boss:spawn(attack)                      -- ends with the boss
task.spawnFor(task.current(), aim)      -- ends with the task that is running now
```

A running task can be handed over: after `yield return ball.OwnTask();` / `ball:ownTask()`, the rest runs only while the ball exists.

**The other way round**, delete an object when its task ends:

```csharp
private IEnumerable<Yield> Flash()
{
    using var flash = new Sprite2D { DrawLayer = "effects" };   // deleted however the task ends
    flash.SetTexture(ScriptDirectory + "flash.png");
    yield return Wait.Frames(30);
}
```

Luau has no `using`. Delete the object as the last thing the task does, and give the task an owner that is deleted with it if it may be stopped earlier.

## Let a task outlive its starter

A task takes the owner of the task that starts it. The helpers of an attack that belongs to the boss end with the boss, with nothing to write. For one that
should stay, such as a score that floats up after the enemy died, say that it belongs to nothing:

```csharp
AddTask(ScorePopup(Boss.X, Boss.Y), owner: TaskOwner.None);
```

```lua
task.spawnFor(nil, scorePopup, x, y)
```

It still ends with the script.

## Get a result back

In Luau a function returns values as usual, waits included: `local choice = menu()`.

In C#, make the routine `async` and give it a type:

```csharp
private async DanmakuTask<int> Volley(int count)
{
    int fired = 0;
    for (int i = 0; i < count; i++)
    {
        fired += Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_RED, Motion.Linear(speed: 2), Shape.Ring(16)).Length;
        await Wait.Frames(10);
    }
    return fired;
}

private async DanmakuTask Attack()
{
    int fired = await Volley(5);
    Console.WriteLine($"{fired} bullets");
}
```

An iterator cannot return a value. Pass it a `Result<T>` to fill:

```csharp
private IEnumerable<Yield> Volley(Result<int> fired)
{
    yield return Wait.Frames(10);
    fired.Set(16);
}

private IEnumerable<Yield> Attack()
{
    var fired = new Result<int>();
    yield return Volley(fired);
    if (fired.HasValue) Console.WriteLine(fired.Value);
}
```

Reading `Value` throws if nothing was set, for example because the routine lost a `Wait.Any`. Make a new `Result` for each call.

## Write async routines in C#

Any routine can be an iterator or an `async DanmakuTask`. Frame for frame they do the same. Mind these rules:

- **A `DanmakuTask` is cold and runs once.** Calling the method runs nothing. It starts when you give it to `AddTask`, await it or yield it. Call the method
  again for a second run.
- **Do not catch `TaskStoppedException`.** A stopped task gets it at the `await` it waits in, so that `finally` and `using` blocks run. If you must catch
  every exception, let this one pass: `catch (Exception e) when (e is not TaskStoppedException)`.
- **Never await a `System.Threading.Tasks.Task`** (`Task.Delay`, file calls ending in `Async`). It would carry on outside the frame. The
  [build reports it](../csharp/build-checks.md).
- **Write `_ =` when a move should only start:** `_ = Boss.MoveTo(192, 60, 60);`. Without it, the compiler warns that the wait is not awaited (`CS4014`).
- **A lambda works too:** `AddTask(async () => { await Wait.Frames(10); title.Delete(); }, owner: title);`. An async lambda given straight to an event
  listener does not: start a task in the listener instead.
