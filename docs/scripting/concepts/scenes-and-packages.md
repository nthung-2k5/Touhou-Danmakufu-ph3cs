---
id: DOC-014
title: "Scenes: how a game is put together"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [tasks-and-frames.md, object-lifetime.md]
related: [../guides/boss-fights.md, ../guides/play-stages.md]
---

<!-- page: DOC-014 -->
# Scenes: how a game is put together

A game is more than one stage. It has a title, some stages, boss fights in them, and screens for winning and losing. All of these are the same kind of
thing seen from a little further away: a part of the game that runs for a while and then ends with an answer.

## One tree of scenes

Each part starts the parts inside it and waits for them. That gives a tree:

```mermaid
flowchart TD
  P[Package: the whole game] --> T["Title screen (answer: Start or Quit)"]
  P --> S["Stage 1 (answer: cleared, or player out)"]
  P --> E["End screen (answer: Retry, Title or Quit)"]
  S --> M[Fairies and midboss]
  S --> F["Boss fight (answer: one result per step)"]
  F --> A[Step: opening attack]
  F --> B[Step: spell card]
```

The code reads like the tree: a package plays the title, looks at the answer, plays a stage, looks at the answer. There is no global "current
state" variable and no table of transitions.

## Script kinds and where they sit

Each script declares a kind, and the kind is its place in the tree.

| Kind | Place |
| --- | --- |
| `package` | the root: menus and stages. It is not a stage itself, has no player and no playfield of its own |
| `stage` | a timeline of waves and boss fights, with a player |
| `plural` | one boss fight of several steps |
| `single` | one step: an attack or a spell card |
| `player` | the character a stage is played with. It hangs beside the stage, not under it |

`single`, `plural` and `stage` can all be started straight from the script list. The engine puts what is missing around them: a single step gets a
boss scene and a stage. That is why you can work on one spell card for a week without the game around it.

## A scene ends with a result

A scene is a routine with tasks of its own. When it returns, what it returns is its result, with a type in C#:

```csharp
public sealed class Confirm : Scene<bool>
{
    protected override async DanmakuTask<bool> Play()
    {
        using Text question = TextMenu.MakeText("Really quit?", 240, 200, 20);
        while (true)
        {
            if (Actions.Ok.IsPressed) return true;
            if (Actions.Cancel.IsPressed) return false;
            await Wait.Frame;
        }
    }
}
```

```lua
local function confirm()
  local question = TextMenu.makeText("Really quit?", 240, 200, 20)
  while true do
    if Actions.pressed("ok") then question:delete() return true end
    if Actions.pressed("cancel") then question:delete() return false end
    yield()
  end
end

local quit = Scene.play(confirm)
```

A scene is over when its routine has returned **and** every task it started has ended. A boss's last explosion can so finish before the next scene
begins, without anyone counting frames.

You can play a scene and wait for it, or start it and go on beside it, asking now and then whether it is done. **A started scene first runs in the
next frame**, unlike a task, which runs at once. That is how a started script behaved in the original, and ported stages rely on it.

## Closing a scene

Closing a scene stops all its tasks at once, and with them the scenes they started. The same happens when the task that started it ends. A boss
fight is closed with the stage, and a menu with the package, without a line of code for it. Cleanup in `finally` and `using` runs on the way out in
C#.

## What the stage framework adds around a stage

A stage script is short because a framework runs around it. For each stage it

- loads the player script, or the one the player picked;
- delivers the [stage events](../reference/stage-events.md) before anything else runs;
- draws the HUD and the background, unless the script or its package brings its own;
- records the keys for a [replay](determinism.md), or plays recorded ones;
- keeps the stage up for 300 frames after its script has ended, so that the last bullets can clear;
- cleans up [what the stage made](object-lifetime.md#package-stage-and-hud-scopes).

A stage from the script list also gets a pause menu and an end screen. A stage a package plays gets neither, because what a pause looks like and what
follows a game over are the package's decisions. [Play stages from a package](../guides/play-stages.md) shows how to make them, and
[Write a boss fight](../guides/boss-fights.md) covers the lower half of the tree.
