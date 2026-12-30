---
id: DOC-011
title: "Who owns what: object lifetime"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [tasks-and-frames.md]
related: [../guides/tasks.md, ../guides/preload-files.md, ../guides/play-stages.md]
---

<!-- page: DOC-011 -->
# Who owns what: object lifetime

A sprite you forgot about keeps being drawn. A task whose boss is gone keeps firing. Both are questions of ownership: which thing goes away
together with which other thing.

## Dropping a variable deletes nothing

A script's variable is a name for something the engine holds. Letting go of the variable, or leaving the function it was declared in, does
nothing to the thing itself: the sprite stays on screen, and nobody can reach it any more. There is no finalizer that would clean up later, on
purpose, since a garbage collector runs at a time nobody can predict and a stage has to play out the same every time.

So everything goes away in one of three ways: you delete it, something it belongs to ends, or the engine is done with it.

**A deleted object stays deleted.** Calls on it do nothing, `IsDeleted` / `isDeleted` says so, and it never comes to stand for another
object, however long you keep the variable. That makes it safe to hold on to a bullet and look later whether it is still there.

## Objects you own and objects the engine owns

What you make to **draw with** is yours: sprites, texts, meshes, primitives. They stay until you delete them or their
[scope](#package-stage-and-hud-scopes) ends. In C# they are `IDisposable`, so a task can tie one to its own life:

```csharp
private IEnumerable<Yield> Flash(float x, float y)
{
    using var flash = new Sprite2D { Position = new(x, y), DrawLayer = "effects" };
    flash.SetTexture(ScriptDirectory + "flash.png");
    flash.SetDestCenter();
    for (int alpha = 255; alpha > 0; alpha -= 15)
    {
        flash.Alpha = alpha;
        yield return Wait.Frame;
    }
}   // gone here, also when the task was stopped half-way
```

```lua
local function flash(x, y)
  local sprite = Objects.Sprite2D.new { position = Types.vec2(x, y), drawLayer = "effects" }
  sprite:setTexture(script.directory() .. "flash.png")
  sprite:setDestCenter()
  for alpha = 255, 0, -15 do
    sprite.alpha = alpha
    yield()
  end
  sprite:delete()   -- not reached if the task is cancelled: then the sprite stays until its scope ends
end
```

Luau has no `using`, so a task that may be cancelled is better started as one that belongs to the sprite, or the sprite is deleted by whoever
cancels.

What **takes part in the stage** is the engine's: shots, enemies, items, the player. A shot deletes itself when it leaves the screen or
hits. You can delete one early, but there is nothing to clean up. The stage holds at most 10000 shots, and **firing into a full stage never
gives null**: `FireOne` / `fireOne` returns a shot that is already deleted, and `Fire` / `fire` returns the ones that fit.
The calls that make a laser or a player shot do return null.

## Tasks that belong to something

A task can belong to an object. It then ends, at the wait it is in, once that object is deleted, and so does every task it starts. This replaces
the "is my boss still alive" test in every loop.

A task can belong to another task the same way, and to nothing at all. The rule for a task started with no owner given is that it **takes the
owner of the task that starts it**. An attack that belongs to the boss starts helpers that belong to the boss, with nothing to write. The
exception is the score popup that should stay after the enemy is gone, which says explicitly that it belongs to nothing.

```mermaid
flowchart TD
  Boss((Boss)) --> A[attack task]
  A --> B[bullet task]
  A --> C[aim task]
  None((nothing)) --> P[score popup]
  A -. starts, but does not own .-> P
```

When the boss is deleted, the attack and the two tasks under it end. The popup finishes on its own. How to write each of these is in
[Run, stop and combine tasks](../guides/tasks.md).

## Package, stage and HUD scopes

Above single objects there are **scopes**. Everything a script draws or plays is entered into the scope of what was running when it was made,
without the script saying so.

| Made by | Task ends or is stopped | Stage ends | Package ends |
| --- | --- | --- | --- |
| a task, with `using` (C#) | deleted | deleted | deleted |
| a stage's script | stays | **deleted** | deleted |
| the package's own HUD | stays | stays, hidden while no stage is on | deleted |
| the package's script | stays | stays | **deleted** |
| shots, enemies, items, the player | their own rules | **deleted** | deleted |

```mermaid
flowchart LR
  subgraph Package scope
    BGM[menu music] --- Badge[REPLAY badge]
    subgraph HUD scope
      Panel[score panel]
    end
    subgraph Stage scope
      Sprites[stage sprites and sounds] --- Shots[shots, enemies, items, player]
    end
  end
```

A stage that ends therefore cleans up after itself, and a title screen's music goes on through it. The camera and the fog go back to
their defaults with the stage. So do the visibility of frame layers and of the other layers the stage itself had hidden or shown. Every
event connection is dropped when a stage *starts*.

## What outlives a stage

- What the package made, and what its HUD made.
- **Preloaded files.** A texture, model or sound loaded ahead stays in memory until it is unloaded, whichever script asked for it. Sounds
  are also let go of when the package closes.
- [Common data](../guides/save-data.md), until a script of another game starts, and whatever was saved to disk.
- Loaded fonts, likewise until another game starts.
- The stage's result, its end state and its replay recording, which the package holds.
