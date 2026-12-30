---
id: DOC-009
title: "The playfield, coordinates and angles"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [3d-scene.md, draw-layers.md]
---

<!-- page: DOC-009 -->
# The playfield, coordinates and angles

Every position and angle in a script is measured from somewhere. There are two rulers, one for the playfield and one for the whole window,
and one convention for angles.

## The playfield

The playfield (the *stage frame*) is the rectangle the player moves in. It is 384 pixels wide and 448 high unless a stage changes it, and it sits
inside a picture of 640 by 480.

```text
(0,0) screen
  +------------------------------------------------+
  |   (0,0) playfield                              |
  |     +---------------------------+              |
  |     | ----> x                   |   panel:     |
  |     | |                         |   score,     |
  |     | v                         |   lives,     |
  |     | y          384 x 448      |   bombs      |
  |     |                           |              |
  |     |                           |              |
  |     +---------------------------+              |
  |                          (384,448) playfield   |
  +------------------------------------------------+
                                        (640,480) screen
```

Its origin is its own top-left corner. **x grows to the right and y grows downward**, as in most 2D graphics and unlike a maths textbook. So
the middle of the top edge is `(192, 0)`, and a boss usually waits around `(192, 90)`. Ask for the size rather than writing the numbers, so
that a stage with another frame still works:

```csharp
Boss.MoveTo(Stage.FrameWidth / 2, 90, 60);
```

```lua
boss:moveTo(Stage.frameWidth() / 2, 90, 60)
```

## Frame pixels and screen pixels

Shots, enemies, items and the player are always in frame pixels. What a script draws depends on the [layer](draw-layers.md) it is on: layers
of the frame space use frame pixels, the ones behind and in front of the frame use screen pixels. The mouse is in screen pixels too.

Both are pixels of the picture the game draws, not of the player's monitor. That picture is scaled to the window afterwards, so nothing in a
script changes when a player picks a larger window.

## Angles in degrees, clockwise

An angle of 0 points right. Because y runs down, growing angles turn **clockwise**: 90 is straight down, toward the player.

```text
                270 (up)
                   |
                   |
   180 (left) -----+-----> 0 (right)
                   |
                   |
                90 (down)
```

A bullet fired at 90 falls; one at 45 goes down and to the right. Angles past 360 or below 0 are fine: a spiral can just keep adding.

## Why the engine and your maths library differ

**The engine takes degrees everywhere, and the languages' own `Math.Sin` and `math.sin` take radians.** Degrees come from the original
Danmakufu, and patterns are easier to read in them: twelve bullets are 30 apart, not 0.5235988. Radians are what every maths library
uses. Mixing the two does not fail, it only aims somewhere odd, so both languages come with a set in degrees:

```csharp
float toPlayer = MathDeg.Atan2(player.Y - Boss.Y, player.X - Boss.X);     // degrees
Vector2 above = new(Boss.X + MathDeg.Cos(270) * 40, Boss.Y + MathDeg.Sin(270) * 40);
```

```lua
local toPlayer = Deg.atan2(player.y - boss.y, player.x - boss.x)          -- degrees
local ax, ay = boss.x + Deg.cos(270) * 40, boss.y + Deg.sin(270) * 40
```

C#'s `MathDeg` works on `float`, the type the engine uses, and has `Direction` and `Angle` to go between an angle and a vector; `Deg` is the
same on `double`. For a bullet aimed at the player you rarely need any of it: a [motion can aim itself](../guides/fire-bullets.md).

The world behind the playfield has three axes and its own conventions: see [The 3D scene](3d-scene.md).
