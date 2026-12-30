---
id: DOC-048
title: "Move and tween objects"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [tasks.md]
related: [fire-bullets.md, tasks.md]
---

<!-- page: DOC-048 -->
# Move and tween objects

**Goal:** move bosses, bullets and pictures, and let any value change smoothly.

**You need** to know how to [wait and run things side by side](tasks.md).

There are two tools. **Stage objects** (enemies, shots, items) move by themselves, with `MoveTo` and motions. **Pictures and text**, and every value that is
not a position on the stage, change by a **tween**.

## Move to a point

```csharp
yield return Boss.MoveTo(192, 100, 60);                          // there after 60 frames; go on then
_ = Boss.MoveTo(100, 80, 60, LerpType.Smooth);                   // only start it
```

```lua
Flow.await(boss:moveTo(192, 100, 60))                            -- there after 60 frames; go on then
boss:moveTo(100, 80, 60, Enums.LerpType.Smooth)                  -- only start it
```

A new move replaces the old one, wherever the object is. To give a speed instead of a time, use `MoveToAtSpeed(x, y, speed)`. For a move that slows down as
it arrives, use `MoveToWeighted(x, y, weight, maxSpeed)`.

A picture moves with a tween of its position:

```csharp
yield return title.TweenPosition(new(192, 100), 40, Ease.OutCubic);
```

```lua
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")
Tween.play(title, { position = Types.vec2(192, 100) }, 40, { ease = Ease.outCubic })
```

## Follow a motion

A stage object can take any motion a bullet can ([The parts of a shot](../concepts/bullet-control.md)). This starts with a run, brakes, then flies at the
player:

```csharp
Motion dive = Motion.Accel(speed: 4, angle: 0, accel: -0.1, max: 0)
    .After(60, Motion.Change(speed: 3, angle: 0, aim: true));
yield return enemy.Move(dive);      // until its last change; then the object flies on
```

```lua
local dive = Motion.accel{ speed = 4, angle = 0, accel = -0.1, max = 0 }
  :after(60, Motion.change{ speed = 3, angle = 0, aim = true })
Flow.await(enemy:move(dive))        -- until its last change; then the object flies on
```

You can also set the speed and heading by hand, frame by frame or once: `enemy.Speed = 2;` and `enemy.DirectionAngle = 90;` / `enemy.speed = 2` and
`enemy.directionAngle = 90`.

## Fade, scale and turn

Say what the value should be, and over how many frames. The start is what it is now.

```csharp
yield return title.TweenAlpha(0, 30, Ease.OutCubic);                 // waits until it is done
title.TweenScale(new(1.5f, 1.5f), 20).Start();                       // only starts it
yield return Wait.All(title.TweenAlpha(255, 20), title.TweenAngleZ(360, 40));   // both at once
yield return Boss.TweenAlpha(128, 30);
```

```lua
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")

Tween.play(title, { alpha = 0 }, 30, { ease = Ease.outCubic })       -- waits until it is done
Tween.to(title, { scale = Types.vec2(1.5, 1.5) }, 20)                -- only starts it
Tween.play(title, { alpha = 255, angleZ = 360 }, 40)                 -- both at once
Tween.play(boss, { alpha = 128 }, 30)
```

What you can rely on:

- **The last value is exactly the target.** The first step is made in the frame the tween starts.
- **A newer tween of the same property takes over.** It goes on from where the value is; the older one stops changing it. You do not have to stop a fade in
  before you fade out.
- **A tween ends when its object is deleted.** To delete the object after the fade, wait for the tween first.
- Stage objects can tween their alpha, colour, scale and turn, but not their position.

> **In C#, a tween that is neither awaited nor started does nothing.** `title.TweenAlpha(0, 30);` alone is a mistake; the build reports it. `Start()` works
> inside a task only.

## Repeat, delay and yoyo

```csharp
title.TweenScale(new(1.1f, 1.1f), 15).Repeat(-1).Yoyo().Start();     // a pulse, until the title is deleted
title.TweenAlpha(0, 30).Delay(60).Start();                           // starts in 60 frames
title.TweenAlpha(255, 30).From(0).Start();                           // from 0, whatever it is now
```

```lua
local Tween = require("@std/draw/tween")
Tween.to(title, { scale = Types.vec2(1.1, 1.1) }, 15, { repeats = -1, yoyo = true })   -- a pulse, until the title is deleted
Tween.to(title, { alpha = 0 }, 30, { delay = 60 })                                     -- starts in 60 frames
Tween.to(title, { alpha = 255 }, 30, { from = { alpha = 0 } })                         -- from 0, whatever it is now
```

`Repeat(1)` plays it once more, so twice in all. -1 repeats for ever. With `Yoyo` every second round runs backwards: `Repeat(1).Yoyo()` goes there and back.

To end a pulse neatly, keep the task and ask it to stop. It finishes the round it is on:

```csharp
TaskHandle pulse = title.TweenScale(new(1.1f, 1.1f), 15).Repeat(-1).Yoyo().Start();
yield return Wait.Frames(300);
pulse.RequestStop();
```

```lua
local Tween = require("@std/draw/tween")
local pulse = Tween.to(title, { scale = Types.vec2(1.1, 1.1) }, 15, { repeats = -1, yoyo = true })
task.wait(300)
pulse:requestStop()
```

## Tween your own value

For anything that is not a property, give a function that takes the value:

```csharp
float reach = 0;
yield return Tween.Value(0f, 120f, 60, v => reach = v, Ease.OutQuad);
Tween.Value(1f, 0f, 60, v => Console.WriteLine(v)).Start(owner: Boss);      // ends with the boss
```

```lua
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")

local reach = 0
Tween.playValue(0, 120, 60, function(v) reach = v end, { ease = Ease.outQuad })
Tween.value(1, 0, 60, function(v) print(v) end, { owner = boss })           -- ends with the boss
```

Numbers, vectors, colours and rectangles work. A value tween belongs to the object you name as owner, and otherwise to nothing.

## Pick an easing curve

The curve says how the change is spread over the time. Without one it is even.

![Every easing curve: time runs to the right, the value runs up from the grey line at the bottom to the one at the top](../images/easing-curves.svg)

| For | Try |
| --- | --- |
| something that comes in | `OutCubic`, `OutQuad`: fast at first, gentle at the end |
| something that leaves | `InCubic`, `InQuad` |
| something that goes from one place to another, or a pulse | `InOutSine`, `Smooth` |
| a menu that pops up | `OutBack`: goes a little too far and comes back |
| something heavy that falls | `OutBounce` |

In Luau the names start with a small letter: `Ease.outCubic`. Any function from 0..1 to 0..1 is a curve too: `t => t * t` / `function(t) return t * t end`.

`Back` and `Elastic` leave the range between start and target on the way. Do not use them for an alpha or a colour.
