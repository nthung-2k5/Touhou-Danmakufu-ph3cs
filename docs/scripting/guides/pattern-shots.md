---
id: DOC-039
title: "Build patterns with PatternShot"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [fire-bullets.md]
related: [../concepts/bullet-control.md]
---

<!-- page: DOC-039 -->
# Build patterns with PatternShot

**Goal:** set up a pattern once and fire it as often as you like, with changes that every bullet goes through on its way.

**You need** to know how to [fire bullets](fire-bullets.md). `PatternShot` is the original engine's `ObjPatternShot`. It suits ported scripts and shapes such as
roses and polygons. For new patterns, try a [motion](../concepts/bullet-control.md) first.

```text
  Ring, count (12, 3), speed (2, 4)          Fan, count (5, 1), angle (90, 15)

        o     o     o                                   *
     o  o  o  o  o  o  o                             / / | \ \
     o o o   *   o o o                              o o  o  o o
     o  o  o  o  o  o  o                          60 75  90 105 120
        o     o     o                       "argument" 15 is the step between two bullets
  12 directions, 3 bullets in each:
  speeds 2, 3 and 4
```

## Configure a pattern once

1. Create the object, outside the loop.
2. Say where it fires from: a parent object, or a fixed point.
3. Pick the pattern and the graphic.
4. Fire it in the loop. **One object can be fired any number of times**, and you can change a setting between two fires.
5. Delete it when you are done. The shots it fired stay.

C#:

```csharp
PatternShot ring = PatternShot.Create()!;    // null only when no stage is running
ring.Parent = Boss;
ring.Pattern = PatternType.Ring;
ring.Graphic = DS.BALL_S_RED;
ring.Delay = 12;
ring.SetSpeed(2, 2);
ring.SetShotCount(22, 1);

while (Boss.Life > 0)
{
    ring.SetAngle(Stage.Rand(0, 360), 0);
    ring.Fire();
    yield return Wait.Frames(30);
}
ring.Delete();
```

Luau:

```lua
local ring = PatternShot.create()
ring.parent = boss
ring.pattern = PatternShot.Pattern.Ring
ring.graphic = DS.BALL_S_RED
ring.delay = 12
ring:setSpeed(2, 2)
ring:setShotCount(22, 1)

while boss.life > 0 do
  ring:setAngle(Stage.rand(0, 360), 0)
  ring:fire()
  task.wait(30)
end
ring:delete()
```

- **Fire from a fixed point** with `SetBasePoint(x, y)` / `setBasePoint(x, y)`. It takes the place of the parent's position.
- **Fire from beside the parent** with `SetBasePointOffset(x, y)`, or `SetBasePointOffsetCircle(angle, radius)`.
- **Start a second pattern from the first** with `Clone()` / `clone()`, then change what differs.

## Set speed, count and angle

Each of the three takes two numbers. What the second one means depends on the pattern:

| Pattern | Count (ways, stack) | Angle (base, argument) | Speed (base, argument) |
| --- | --- | --- | --- |
| `Fan` | bullets, rows | the middle; degrees between two bullets | slowest row, fastest row |
| `Ring` | bullets around, rows | the first bullet; degrees each row is turned further | slowest row, fastest row |
| `Arrow` | arrows around, bullets in each | the first arrow; degrees between its bullets | at the tip, at the ends |
| `Polygon` | corners, bullets on each side | the turn; how many corners a side skips (2 of 5 makes a star) | at a corner; not used |
| `Ellipse` | bullets; not used | the direction of the axis; where the first bullet is | along the axis, across it |
| `ScatterAngle` | their product is the number of bullets | the middle; most degrees to either side | slowest row, fastest row |
| `ScatterSpeed` | directions, bullets in each | the first; degrees each row is turned further | least, most |
| `Scatter` | their product is the number of bullets | the middle; most degrees to either side | least, most |
| `Line` | bullets, rows | the direction; the angle the line is seen under | slowest row, fastest row, for the line's ends |
| `Rose` | petals, bullets in each | the turn; how far one row is turned, in steps | at the gaps, at the tips |

The names ending in `Aimed` measure the base angle from the line to the player.

> **With one row, only the base speed counts.** The speed argument is the speed of the last row, not something added to each.

The scatter patterns use the stage's random generator, so replays draw the same numbers.

`ShootRadius` / `shootRadius` starts the bullets that many pixels out along their direction.

## Add transforms

A transform is a change that every bullet goes through after it was fired. Add them in order, before you fire:

```csharp
PatternShot werewolves = PatternShot.Create()!;
werewolves.Parent = Boss;
werewolves.Pattern = PatternType.Ring;
werewolves.Graphic = DS.RICE_M_PURPLE;
werewolves.SetShotCount(28, 1);
werewolves.SetSpeed(3, 3);
werewolves.AddTransform(TransformType.Wait, 30);                        // fly straight for 30 frames
werewolves.AddTransform(TransformType.GraphicChange, DS.RICE_M_RED);    // then turn red
werewolves.AddTransform(TransformType.ToSpeedAngle, 60, 1, 90);         // and ease to speed 1, straight down, over 60
werewolves.Fire();
```

```lua
local Transform = PatternShot.Transform
local werewolves = PatternShot.create()
werewolves.pattern = PatternShot.Pattern.Ring
werewolves:setBasePoint(192, 100)
werewolves.graphic = DS.RICE_M_PURPLE
werewolves:setShotCount(28, 1)
werewolves:setSpeed(3, 3)
werewolves:addTransform(Transform.Wait, 30)                        -- fly straight for 30 frames
werewolves:addTransform(Transform.GraphicChange, DS.RICE_M_RED)    -- then turn red
werewolves:addTransform(Transform.ToSpeedAngle, 60, 1, 90)         -- and ease to speed 1, straight down, over 60
werewolves:fire()
```

Which numbers a transform takes is in the [API reference](../csharp/api/patternshot.md), under `TransformType`. `SetTransform(slot, ...)` replaces one that is
already there; slots count from 0.

`AddPatternA1` to `AddPatternC2` are the original's movement patterns. For their numbers, `StgObject.NoChange` (C#) keeps a value as it is.

## Fire lasers from a pattern

Set the kind, and the lasers' width and length:

```csharp
PatternShot beams = PatternShot.Create()!;
beams.Parent = Boss;
beams.Kind = PatternShotKind.CurveLaser;       // or LooseLaser, StraightLaser
beams.Pattern = PatternType.Ring;
beams.Graphic = DS.RICE_M_PURPLE;
beams.SetLaserParameter(8, 128);               // width, length
beams.SetShotCount(28, 1);
beams.SetSpeed(6, 6);
beams.AddTransform(TransformType.AddSpeedAngle, 30, 0, 0, -8);    // for 30 frames, from the start: turn by -8 a frame
beams.AddTransform(TransformType.AddSpeedAngle, 30, 30, 0, 8);    // for 30 frames, from frame 30: turn back
beams.Fire();
```

```lua
local Transform = PatternShot.Transform
local beams = PatternShot.create()
beams:setBasePoint(192, 100)
beams.kind = PatternShot.Kind.CurveLaser       -- or LooseLaser, StraightLaser
beams.pattern = PatternShot.Pattern.Ring
beams.graphic = DS.RICE_M_PURPLE
beams:setLaserParameter(8, 128)                -- width, length
beams:setShotCount(28, 1)
beams:setSpeed(6, 6)
beams:addTransform(Transform.AddSpeedAngle, 30, 0, 0, -8)    -- for 30 frames, from the start: turn by -8 a frame
beams:addTransform(Transform.AddSpeedAngle, 30, 30, 0, 8)    -- for 30 frames, from frame 30: turn back
beams:fire()
```

The samples `SampleB01` to `SampleB04` in `script/sample/` show more of them ([Samples](../reference/samples.md)).
