---
id: DOC-007
title: "How scripts, tasks and frames work"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [frame-lifecycle.md, object-lifetime.md, ../reference/waits.md, ../guides/tasks.md]
---

<!-- page: DOC-007 -->
# How scripts, tasks and frames work

The engine advances a game sixty times a second. Each of those steps is a **frame**, and nearly everything in a script is about spreading
work over frames: move for sixty of them, then fire, then wait forty more. This page explains the one idea that makes that readable, the
task, and what to expect of it. The samples are in both languages; the rules are the same in both.

## A script is a set of tasks

A **task** is a function that can stop in the middle, let the rest of the game go on, and continue later from where it stopped. A script
starts with one, its main loop, and may start any number of others. A boss that moves while it fires is two tasks, each as simple as if it
were alone:

```csharp
public override IEnumerable<Yield> MainLoop()
{
    AddTask(Drift());                 // runs beside this one from here on
    while (true)
    {
        Shot.Fire(Boss.X, Boss.Y, DS.BALL_M_RED, Motion.Linear(2, 90), Shape.Ring(12));
        yield return Wait.Frames(40);
    }
}

private IEnumerable<Yield> Drift()
{
    while (true)
    {
        yield return Boss.MoveTo(Stage.Rand(100, 280), 90, 120);
    }
}
```

```lua
local function drift()
  while true do
    task.wait(boss:moveTo(Stage.rand(100, 280), 90, 120))
  end
end

local function mainLoop()
  task.spawn(drift)                   -- runs beside this one from here on
  while true do
    Shot.fire(boss.x, boss.y, { style = DS.BALL_M_RED, motion = Motion.linear{ speed = 2, angle = 90 }, shape = Shape.ring{ n = 12 } })
    task.wait(40)
  end
end
```

Tasks are not threads. **Everything runs on the engine's thread**, one task after the other, and a task is only ever interrupted where it
waits. Two tasks can therefore share a variable with no locks, and between two waits nothing else in the game changes. The other side of
that bargain is that the C# API must not be used from any other thread: `Task.Run`, timers and the thread pool are outside the game (the
build warns about them, [DMK2004 and DMK2008](../csharp/build-checks.md)).

## What a wait does

A wait hands control back to the engine together with a condition for coming back: next frame, after a number of frames, when something
becomes true, when another routine has ended. The engine finishes the frame, draws it, and asks again in the next one. A task that waits
costs almost nothing.

**A loop with no wait never gives control back.** In C# the game freezes, since the engine is waiting for a frame that never ends (the build
warns about the obvious cases, DMK2001). In Luau each task has a budget of steps per frame, and one that uses it up is stopped with an error
instead. The budget counts steps and not time so that a script stops at the same place on every machine.

## When a new task first runs

A task that script code starts **runs at once**, up to its first wait, before the line after it. Only then does the code that started it
carry on, in the same frame. From the next frame on it takes its own turn.

```mermaid
sequenceDiagram
  participant E as Engine
  participant A as Task A
  participant B as Task B
  participant C as Task C
  Note over E,C: Frame 1
  E->>A: run until its wait
  E->>B: run until its wait
  Note over E,C: Frame 2
  E->>A: continue
  A->>C: start (runs to its first wait)
  C-->>A: back to the line after the start
  A-->>E: waits
  E->>B: continue
  Note over E,C: Frame 3
  E->>A: continue
  E->>B: continue
  E->>C: continue (last: it was added last)
  Note over E,C: Frame 4 has the same order
```

This holds for anything started from a task, from an event listener or from `Initialize` / `initialize`. What the *engine* starts waits for
the next frame instead: a script's main loop, a child script, a scene, a stage. The difference matters when a task needs its own handle in its
first step: starting it has not returned yet, so it asks for the running task (`TaskHandle.Current`, `task.current()`).

## The order tasks run in

Every frame, tasks continue in the order they were created. That makes a stage repeatable, and it has a consequence for reading values: a task
sees what earlier tasks did this frame, and what later ones did last frame. (The original engine walked its tasks the other way round, which
is worth remembering when a [ported script](../porting-from-dnh.md) behaves a frame differently.)

An **error ends only the task it was raised in**. It is logged, and for C# shown on screen; the other tasks go on, so one broken pattern does
not take the stage with it. A task that waits for a failing routine as a part of itself fails with it.

## When a script is over

A script is over when its main loop **and** every task it started have ended. A boss step whose main loop has returned still goes on while its
last pattern is firing. A task that loops forever keeps its script alive forever, unless it
[belongs to something](object-lifetime.md#tasks-that-belong-to-something) that goes away, or the script is closed (`CloseScript()`,
`script.close()`), which stops all its tasks at the end of the frame.

## Iterators and async routines in C#

C# has two ways to write a function that can stop, and the engine takes both. An **iterator** returns `IEnumerable<Yield>` and says
`yield return`; an **async routine** returns `DanmakuTask` and says `await`. Frame for frame they do the same.

```csharp
private IEnumerable<Yield> OpenIterator()
{
    yield return Boss.MoveTo(192, 90, 60);
    yield return Wait.Frames(30);
}

private async DanmakuTask OpenAsync()
{
    await Boss.MoveTo(192, 90, 60);
    await Wait.Frames(30);
}
```

An async routine can return a value, which an iterator cannot, and that is the usual reason to choose it. It looks like .NET's `async Task`
but is a different thing: it runs on the script's own tasks, uses no thread pool, and **does nothing until something runs it**. Calling one and
dropping the result is a bug the build points out (DMK2005). `Yield` is a union, a closed list of the answers a task can give, so the
compiler can check that the scheduler handles each of them.

Luau needs none of this: any function can wait, at any depth of calls, as long as a task is running it.

From here, [what happens in one frame](frame-lifecycle.md) puts the tasks between the engine's own work, [who owns what](object-lifetime.md)
says when tasks and objects go away, and the practical side is in [Run, stop and combine tasks](../guides/tasks.md) and the table of
[waits](../reference/waits.md).
