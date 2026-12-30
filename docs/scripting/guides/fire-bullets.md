---
id: DOC-037
title: "Fire bullets"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md]
related: [../concepts/bullet-control.md, ../reference/shot-item-sheets.md, lasers.md, pattern-shots.md]
---

<!-- page: DOC-037 -->
# Fire bullets

**Goal:** fire patterns of enemy bullets, aim them, and change how they fly.

**You need** the [playfield and its angles](../concepts/coordinates.md): 0 points right, 90 down. The examples run in a task of a stage or a boss step.

Every pattern has three parts: a **style** (the look), a **shape** (how many, in which directions) and a **motion** (how each one flies). One call
fires them all.

## Fire a ring, a fan and a stack

```text
   Ring, n = 8            Spread, n = 5, arc = 60       Ring, n = 4, stack = 3

        o                                                       o
     o     o                       *                            o
                                                                o
    o   *   o                    / /|\ \                  o o o * o o o
                                o o o o o                       o
     o     o                    |<- 60 ->|                      o
        o                                                       o
```

C#:

```csharp
// 24 bullets all around
Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, Motion.Linear(speed: 2), Shape.Ring(24));

// 5 bullets over 60 degrees, the middle one straight down
Shot.Fire(Boss.X, Boss.Y, DS.BALL_M_RED, Motion.Linear(speed: 3, angle: 90), Shape.Spread(5, arc: 60));

// 12 directions, 3 bullets in each, every one 0.5 faster than the one before; they start 16 pixels out
Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_GREEN, Motion.Linear(speed: 1.5), Shape.Ring(12, stack: 3, stackSpeed: 0.5, radius: 16));
```

Luau:

```lua
-- 24 bullets all around
Shot.fire(boss.x, boss.y, { style = DS.RICE_S_BLUE, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 24 } })

-- 5 bullets over 60 degrees, the middle one straight down
Shot.fire(boss.x, boss.y, {
  style = DS.BALL_M_RED, motion = Motion.linear{ speed = 3, angle = 90 }, shape = Shape.spread{ n = 5, arc = 60 },
})

-- 12 directions, 3 bullets in each, every one 0.5 faster than the one before; they start 16 pixels out
Shot.fire(boss.x, boss.y, {
  style = DS.BALL_S_GREEN, motion = Motion.linear{ speed = 1.5 },
  shape = Shape.ring{ n = 12, stack = 3, stackSpeed = 0.5, radius = 16 },
})
```

To give bullets a spawn effect before they move and hurt, add a delay in frames: `new BulletStyle(DS.RICE_S_BLUE, Delay: 30)`, or `delay = 30` in the
Luau table.

Make a shape or motion that you use often once, outside the loop. They never change after they are made.

> **At most 10000 shots exist at once.** Past that, `Fire` returns fewer shots than you asked for. `FireOne` never returns null or nil: at the cap you get
> a shot that is already deleted, on which every call does nothing.

## Aim at the player

Set `aim`. The motion's angle is then measured from the line to the player, so 0 is straight at them:

```csharp
Shot.Fire(Boss.X, Boss.Y, DS.BALL_M_RED, Motion.Linear(speed: 3, aim: true), Shape.Spread(3, arc: 30));
```

```lua
Shot.fire(boss.x, boss.y, {
  style = DS.BALL_M_RED, motion = Motion.linear{ speed = 3, aim = true }, shape = Shape.spread{ n = 3, arc = 30 },
})
```

The player's position is read when the shot is fired. An even number of bullets in the spread leaves a gap where the player stands.

## Change the motion later

Add `After` / `after` with a frame count and what happens then:

```csharp
// starts fast, slows to 1, and after 60 frames goes for the player at 3
Motion slowThenAim = Motion.Accel(speed: 5, accel: -0.1, max: 1).After(60, Motion.Change(speed: 3, angle: 0, aim: true));
Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, slowThenAim, Shape.Ring(24));
```

```lua
-- starts fast, slows to 1, and after 60 frames goes for the player at 3
local slowThenAim = Motion.accel{ speed = 5, accel = -0.1, max = 1 }:after(60, Motion.change{ speed = 3, angle = 0, aim = true })
Shot.fire(boss.x, boss.y, { style = DS.RICE_S_BLUE, motion = slowThenAim, shape = Shape.ring{ n = 24 } })
```

What the bullet keeps depends on the motion you give:

| The later motion | Sets | Keeps |
| --- | --- | --- |
| `Linear` | speed and angle; acceleration, limit and spin become 0 | nothing |
| `Accel` | all five values | nothing |
| `Change` | only what you name | the rest |

`max` is the speed at which an acceleration stops. For a negative acceleration it is the lowest speed. `spin` turns the bullet by that many degrees each
frame.

## Vary each bullet

Put a random range in place of any number of a motion. Each bullet draws its own value:

```csharp
Shot.Fire(Boss.X, Boss.Y, DS.BALL_S_BLUE, Motion.Linear(speed: Rng.Range(1, 3), angle: Rng.Angle()), Shape.Ring(30));
```

```lua
Shot.fire(boss.x, boss.y, {
  style = DS.BALL_S_BLUE, motion = Motion.linear{ speed = Rng.range(1, 3), angle = Rng.angle() }, shape = Shape.ring{ n = 30 },
})
```

`Rng.Angle()` is any direction. The values come from the **stage's own generator**, so a replay draws the same ones. For a number that the whole pattern
shares, use `Stage.Rand(a, b)` / `Stage.rand(a, b)` instead.

## Fire from an object with an emitter

An emitter fires a pattern from an object again and again, without a task:

```csharp
Shot ball = Shot.FireOne(Boss.X, Boss.Y, DS.BALL_L_BLUE, Motion.Linear(speed: 2, angle: 90));
Emitter trail = ball.Emit(DS.BALL_S_BLUE, Motion.Linear(speed: Rng.Range(0.5, 1.5), angle: Rng.Angle()), every: 2, times: 150);
```

```lua
local ball = Shot.fireOne(192, 60, { style = DS.BALL_L_BLUE, motion = Motion.linear{ speed = 2, angle = 90 } })
local trail = ball:emit{
  style = DS.BALL_S_BLUE, motion = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }, every = 2, times = 150,
}
```

- `every` is the number of frames between fires; 1 if left out. `times` is how often it fires; without it, the emitter goes on until its object is gone.
- The first fire is in the same frame, after the scripts have run.
- `trail.Stop()` / `trail:stop()` ends it. `await trail.Done` / `Flow.await(trail)` waits for it.
- An emitter counts as work of the task that made it. The script is not over while it still fires.

## Load your own graphics

The `DS` graphics are the engine's default sheet. To use your own, write a [shot sheet](../reference/shot-item-sheets.md) and load it before firing:

```csharp
Shot.LoadEnemyShotData(ScriptDirectory + "myshots.toml");
Shot.Fire(Boss.X, Boss.Y, 1, Motion.Linear(speed: 2), Shape.Ring(16));   // graphic 1 of the sheet
```

```lua
Shot.loadEnemyShotData(script.directory() .. "myshots.toml")
Shot.fire(192, 60, { style = 1, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 16 } })   -- graphic 1 of the sheet
```

In C# the build can turn the sheet's names into constants: see
[Name shot graphics](../csharp/assets.md#name-shot-graphics).

A sheet that uses a number of the default sheet replaces that graphic. The call returns false if the file has a mistake; the log then
says which.

See also [Fire lasers](lasers.md), [Build patterns with PatternShot](pattern-shots.md) and [Ways to move a bullet](../concepts/bullet-control.md).
