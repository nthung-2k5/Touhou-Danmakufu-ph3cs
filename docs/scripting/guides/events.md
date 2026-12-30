---
id: DOC-041
title: "React to stage events"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../reference/stage-events.md]
related: [../reference/stage-events.md, tasks.md]
---

<!-- page: DOC-041 -->
# React to stage events

**Goal:** do something when a shot is grazed, the player is hit, an item is taken, or something of your own happens.

**You need** the list of [stage events](../reference/stage-events.md).

## Connect a listener

1. Connect in the script's `Initialize` / `initialize`, or in a player's `Create` / `create`. **Every connection to a stage event is dropped when a stage
   starts**, and these run after that.
2. Give the listener an owner if it should stop with something.

C#:

```csharp
private int _grazed;

public override void Initialize()
{
    Events.Graze.Connect(e => _grazed++);
    Events.PlayerHit.Connect(by => AddTask(Flash()), owner: Boss);   // ends by itself once the boss is deleted
}

private IEnumerable<Yield> Flash() { yield return Wait.Frames(10); }
```

Luau:

```lua
local grazed = 0

Events.graze:connect(function(shot, x, y) grazed += 1 end)
Events.playerHit:connect(function(by)
  task.spawn(function() task.wait(10) end)
end, boss)                                   -- ends by itself once the boss is deleted
```

> **A listener cannot wait.** Start a task for anything that takes time. In C#, do not pass an async lambda to `Connect`: it would carry on outside the
> frame.

- To end a connection yourself, keep it: `connection.Dispose()` in C#, `connection:disconnect()` in Luau.
- **A listener that fails is logged, and the others still run.**
- For one single event, Luau has `Events.playerHit:once(f)`.

The events of a frame arrive at the start of the next one, before any task runs.

## Wait for the next event

In a task, wait for the signal itself:

```csharp
StgObject? by = await Events.PlayerHit;          // in an async routine: the next hit, and what hit
var (shot, x, y) = await Events.Graze;
```

```csharp
var by = new Result<StgObject?>();
yield return Events.PlayerHit.Next(by);          // the same in an iterator
```

```lua
local by = Flow.await(Events.playerHit)          -- the next hit, and what hit
local shot, x, y = Flow.await(Events.graze)
```

A signal can also be a branch: `Wait.Any(Events.PlayerHit.Next(), Wait.Frames(600))` / `Flow.race(Events.playerHit, 600)`.

## See every event in a frame

Several shots can be grazed in one frame. Waiting for the signal in a loop gives you **only the first of them**. A stream keeps each one until you read it:

```csharp
using var grazes = Events.Graze.Stream();
while (true)
{
    var (shot, x, y) = await grazes;
    Shot.FireOne(x, y, DS.BALL_S_RED, Motion.Linear(speed: 1, aim: true));
}
```

```lua
local grazes = Events.graze:stream()
while true do
  local shot, x, y = Flow.await(grazes)
  Shot.fireOne(x, y, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 1, aim = true } })
end
```

A stream collects from the moment you make it. In C# end it with `using`. In Luau it ends with the task that made it, or at `grazes:close()`.

## Recognise your own objects

The objects in an event are ordinary `Shot`, `Enemy` and `Item` objects. Two rules:

- **They may be deleted already.** A shot that hit the player usually is. Check `IsDeleted` / `isDeleted` before you use one. Setting something on a
  deleted object does nothing.
- **Compare them with `==`.** The object in the event is not the very one you made, but it is equal to it.

To keep data for each object, C# can use the object as a dictionary key. In Luau use its `handle`, because each event makes a new table:

```csharp
var marked = new HashSet<Shot>();
marked.UnionWith(Shot.Fire(Boss.X, Boss.Y, DS.BALL_M_RED, Motion.Linear(speed: 2), Shape.Ring(12)));

Events.Graze.Connect(e =>
{
    if (marked.Contains(e.Shot) && !e.Shot.IsDeleted) e.Shot.DirectionAngle += 180;   // grazed: turn back
});
```

```lua
local marked = {}
for _, bullet in Shot.fire(192, 60, { style = DS.BALL_M_RED, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 12 } }) do
  marked[bullet.handle] = true
end

Events.graze:connect(function(shot)
  if marked[shot.handle] and not shot.isDeleted then shot.directionAngle += 180 end   -- grazed: turn back
end)
```

## Make your own signals

1. Make a signal where both sides can reach it.
2. Connect on one side, fire on the other. The listeners run at once, in the order they connected.

```csharp
public static class Messages
{
    public static readonly Signal<int> BossEnraged = new("Boss.Enraged");   // the name is used in error reports
}

public sealed class Enraged : BossStep
{
    public override void Initialize() => Messages.BossEnraged.Connect(level => Console.WriteLine(level), owner: Boss);

    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Until(() => Boss.Life < 500);
        Messages.BossEnraged.Fire(2);
    }
}
```

```lua
local bossEnraged = Signal.new()

local connection = bossEnraged:connect(function(level) print(level) end)
bossEnraged:fire(2)
connection:disconnect()
```

`Signal` without a type carries no value. Everything above works on your own signals too: waiting, streams and owners.

**Which scripts can share one?**

- **C#:** code in the same DLL. A player and a stage in two DLLs cannot see each other's types. They can share values through
  [common data](save-data.md), but that notifies nobody.
- **Luau:** scripts that require the same module, a player and a stage included. See
  [Share state and signals between scripts](../luau/modules.md#share-state-and-signals-between-scripts).

A stage does not drop the listeners of your own signals. Give them an owner, or a static signal keeps calling code of a stage that is over.
