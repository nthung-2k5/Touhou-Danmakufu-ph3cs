---
id: DOC-059
title: "Fade between scenes and stages"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [play-stages.md]
related: [preload-files.md, play-stages.md]
---

<!-- page: DOC-059 -->
# Fade between scenes and stages

**Goal:** go from one stage or screen to the next without a black frame.

**You need** a [package that plays stages](play-stages.md).

The trick is always to keep the last picture on top, change everything under it, and let it fade.

```text
 frame        ...   n        n+1       n+2       n+3     ...    n+18
 on top             -        [last picture held ]        [ fades away ]
 underneath   stage 1        closed,   stage 2,  stage 2,
              held           stage 2   1st tick  2nd tick, then playing on
                             starts
```

## Swap stages with no black frame

Hold the stage when it ends, and ask for a fade when you start the next:

```csharp
await StartStage(new Stage1(), holdWhenOver: true);
await StartStage(new Stage2(), holdWhenOver: true, transitionFade: 16);     // fades over 16 frames
```

```lua
local Stages = require("@std/game/stages")
local here = script.directory()
Flow.await(Stages.start(here .. "Stage1.lua", { holdWhenOver = true }))
Flow.await(Stages.start(here .. "Stage2.lua", { holdWhenOver = true, transition = { fade = 16 } }))
```

> **The picture is let go after two frames of the new stage, whether its files are loaded or not.** For a stage with big files, load them first, behind a picture
> you hold yourself: [Load the next stage behind a transition](preload-files.md#load-the-next-stage-behind-a-transition).

## Hold and release a picture yourself

For menus and other screens of the package:

```csharp
Transition.Hold();                 // the last picture stays, above everything
title.Delete();                    // change what you like
var menu = new TextMenu(["Start", "Quit"], 260, 240);
await Wait.Frames(2);              // let the new screen be drawn
Transition.Release(fadeFrames: 30);
```

```lua
local Transition = require("@std/ui/transition")
local TextMenu = require("@std/ui/textmenu").TextMenu
Transition.hold()                  -- the last picture stays, above everything
title:delete()                     -- change what you like
local menu = TextMenu.new({ "Start", "Quit" }, 260, 240)
task.wait(2)                       -- let the new screen be drawn
Transition.release(30)
```

- **A held picture stays until you release it**, also when a stage ends. If a screen seems frozen, look for a missing `Release`.
- `Transition.Clear()` / `Transition.clear()` takes it away at once.
- Holding again while one is held keeps the first picture.
- The game goes on under the picture. Do not let the player act before it is gone.

## Cover only the playfield

So that the [HUD](hud.md) beside it stays alive:

```csharp
Transition.Hold(TransitionArea.Frame);
await StartStage(new Stage2(), holdWhenOver: true, transitionFade: 16, transitionArea: TransitionArea.Frame);
```

```lua
local Transition = require("@std/ui/transition")
local Stages = require("@std/game/stages")
Transition.hold("frame")
Stages.start(script.directory() .. "Stage2.lua", { holdWhenOver = true, transition = { fade = 16, area = "frame" } })
```

If the package has a HUD on screen, a stage's transition does this by itself. Ask for the whole screen with `TransitionArea.Screen` / `area = "screen"`.

## Make a custom effect

Capture the picture under a name, and show it with a sprite you can treat like any other:

```csharp
private async DanmakuTask Shrink()
{
    Transition.Capture();
    using var old = new Sprite2D { DrawLayer = "transition", Position = new(320, 240) };
    old.SetTexture(Transition.Texture);
    old.SetDestCenter();
    await Wait.All(old.TweenScale(new(0, 0), 40, Ease.InBack), old.TweenAngleZ(90, 40));
}
```

```lua
local Transition = require("@std/ui/transition")
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")

local function shrink()
  Transition.capture()
  local old = Objects.Sprite2D.new{ drawLayer = "transition", position = Types.vec2(320, 240) }
  old:setTexture(Transition.TEXTURE)
  old:setDestCenter()
  Tween.play(old, { scale = Types.vec2(0, 0), angleZ = 90 }, 40, { ease = Ease.inBack })
  old:delete()
end
```

Start it in the same frame in which you change the screen. The numbers assume the usual picture of 640 × 480. Give the sprite a
[shader](../shaders.md) for a wipe or a dissolve.

For a plain fade, `AddTask(Transition.FadeOut())` / `Transition.fade()` does all of this.
