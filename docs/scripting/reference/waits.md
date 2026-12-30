---
id: DOC-020
title: "Waits"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/tasks-and-frames.md]
related: [../concepts/tasks-and-frames.md, ../guides/tasks.md]
---

<!-- page: DOC-020 -->
# Waits

What a task can wait for, in both languages. A wait only works inside a task. Why tasks wait at all is in
[Tasks and frames](../concepts/tasks-and-frames.md); recipes are in [Run, stop and combine tasks](../guides/tasks.md).

## Every wait in C# and Luau

C# writes `yield return <wait>;` in an iterator and `await <wait>;` in an `async DanmakuTask`.

| Resumes | C# | Luau |
| --- | --- | --- |
| next frame | `Wait.Frame` | `yield()` |
| `n` frames from now; `n` ≤ 0 does not wait in C# | `Wait.Frames(n)` | `task.wait(n)` (1 if left out) |
| when a condition holds; tested at once, then once a frame | `Wait.Until(() => condition)` | `Flow.waitUntil(function() return condition end)` |
| when a routine has ended | the routine: `Routine()` | `Flow.run(f, ...)`, or call `f(...)` |
| when a running task has ended | `Wait.Until(() => handle.IsDone)` | `Flow.await(t)` |
| when a task is asked to stop | `handle.WhenStopRequested` | `Flow.await(t:whenStopRequested())` |
| when a move is over | `obj.MoveTo(x, y, frames)`, `obj.Move(motion)` | `Flow.await(obj:moveTo(x, y, frames))`, `Flow.await(obj:move(motion))` |
| when an object is deleted | `obj.Deleted` | `Flow.await(obj.deleted)` |
| when an enemy's life is 0, or it is deleted | `enemy.Defeated` | `Flow.await(enemy.defeated)` |
| when a signal fires next | `signal.Next()`, `signal.Next(result)`; `await signal` | `Flow.await(signal)` |
| for each fire of a signal in turn | `stream.Next(result)`; `await stream` | `Flow.await(stream)` |
| when an emitter has stopped | `emitter.Done` | `Flow.await(emitter)` |
| when a file is loaded, or cannot be | `load.Done`; `await load` | `Flow.await(load)` |
| when a tween is done | the tween: `sprite.TweenAlpha(0, 30)` | `Tween.play(...)`, or `Flow.await(Tween.to(...))` |
| when a scene or a stage run has ended | `sceneRun.Done`; `await sceneRun`; `await stageRun` | `Flow.await(scene)`, `Flow.await(run)` |
| only while an object exists | `obj.OwnTask()` | `obj:ownTask()` (does not wait) |

## All and Any / race

| | C# | Luau |
| --- | --- | --- |
| when every branch has ended | `Wait.All(a, b, ...)` | `Flow.all(a, b, ...)` |
| when the first has ended | `Wait.Any(a, b, ...)` | `Flow.race(a, b, ...)` |
| which one was first | `Wait.Any(winner, a, b, ...)`, `winner` a `Result<int>`, counting from 0 | the first value `Flow.race` returns, counting from 1; then the winner's values |
| with no branch | `Wait.All()` does not wait; `Wait.Any()` throws `ArgumentException` | `Flow.all()` returns; `Flow.race()` is an error |

```csharp
var winner = new Result<int>();
yield return Wait.Any(winner, Boss.Defeated, Wait.Frames(600));
if (winner.Value == 1) Boss.Life = 0;   // ten seconds passed first
```

```lua
local which = Flow.race(boss.defeated, 600)
if which == 2 then boss.life = 0 end   -- ten seconds passed first
```

A branch is anything in the table above. In Luau a routine becomes a branch as a task: `Flow.race(task.spawn(attack), 600)`.

## Ties and stopping order

- The branches start at once and run in the order listed, each frame.
- If two would end in the same frame, the one **listed first** wins. In C# the branches after it do not run that frame.
- **The losing branches are stopped at once and run their cleanup**: `using` and `finally` blocks in C#. In Luau, tasks among them are cancelled and
  signals disconnected. The waiting task carries on in the same frame.
- Only what a branch owns is stopped. A task it started that belongs to nothing or to an object goes on.
- Stopping the task that waits stops every branch.
- An exception in a C# branch ends the waiting task and stops the other branches. In Luau a failed task has ended, so the wait for it is over.
- A file being loaded is not a task: a race that drops it does not stop the load.

## What can be awaited

| | C# `await` | Luau `Flow.await` |
| --- | --- | --- |
| Accepts | any `Yield`, an iterator routine, a `DanmakuTask`, a `Signal`, a `SignalStream`, an `AssetLoad`, a `SceneRun`, a `StageRun` | a number, a `Task`, a signal, a stream, a function, a table with `poll()` |
| Gives back | the result of a `DanmakuTask<T>`, a signal's value, whether a file loaded, a scene's or stage's result | the values of what was waited for |
| Anything else | does not compile, or throws | raises an error |

- **Awaiting a `System.Threading.Tasks.Task` throws** an exception. The build reports it earlier, as
  [DMK2002](../csharp/build-checks.md#frame-task-diagnostics).
- A stopped C# task throws `TaskStoppedException` at the `await` it is in. Do not catch it.
- A wait outside a task is an error in Luau. In C#, `TaskHandle.Current`, `Tween.Start` and `OwnTask` throw `InvalidOperationException` there.
