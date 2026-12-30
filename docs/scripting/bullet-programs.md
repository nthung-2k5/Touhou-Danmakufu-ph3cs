---
id: DOC-063
title: "Give bullets a program"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [concepts/bullet-control.md, reference/bullet-program-language.md, guides/fire-bullets.md]
related: [reference/bullet-program-language.md, concepts/bullet-control.md]
---

<!-- page: DOC-063 -->
# Give bullets a program

**Goal:** thousands of bullets that each decide for themselves: they turn, split, home in or wave, without a script call per bullet.

**You need** to know [the ways to move a bullet](concepts/bullet-control.md). A motion or a task is often enough.

A bullet program is a small text in a language of its own, described in [The bullet program language](reference/bullet-program-language.md). The engine
compiles it and runs it on every bullet you fire with it, every frame.

## Load and fire a program

1. Write the program in a `.bullet` file beside your script. This one flies out, slows down, then turns to the player:

    ```glsl
    bullet_type motion;

    uniform int   turn_at = 60;
    uniform float turn_speed = 3.0;

    void update() {
        SPEED = max(SPEED - 0.1, 1.0);
        at(turn_at) {
            SPEED = turn_speed;
            ANGLE = angle_to(POSITION, PLAYER_POSITION);
        }
    }
    ```

2. Load it once, and fire bullets with it. The motion gives their first speed and heading.

    ```csharp
    var curve = BulletProgram.Load(ScriptDirectory + "curve.bullet");
    Shot.Fire(x, y, DS.RICE_S_BLUE, curve, Shape.Ring(24), Motion.Linear(4));
    ```

    ```lua
    local Program = require("@std/bullets/program")
    local curve = Program.load(script.directory() .. "curve.bullet")
    Shot.fire(x, y, { style = DS.RICE_S_BLUE, program = curve, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 4 } })
    ```

> **A program that does not compile throws** (C#) or raises an error (Luau) when you load it. The message lists every mistake with its line, and it is on
> screen and in the log too. Load programs in `Initialize` / `initialize`, so that you see it at once.

> **A file is compiled once in a session.** If you change it, restart the engine. Reloading the script is not enough.

- Only the motion's start counts. Changes added with `After` / `:after` are ignored: a program does that itself.
- A short program can stand in the script: `BulletProgram.Source("""...""")` / `Program.source([[...]])`.

## Set uniforms

A `uniform` is a number you give when you fire. It is the same for all bullets of that shot:

```csharp
var curve = BulletProgram.Load(ScriptDirectory + "curve.bullet");
Shot.Fire(x, y, DS.RICE_S_BLUE, curve, Shape.Ring(24), Motion.Linear(4),
          uniforms: new() { { "turn_at", 40.0 }, { "turn_speed", 2.5 } });
```

```lua
local Program = require("@std/bullets/program")
local curve = Program.load(script.directory() .. "curve.bullet")
Shot.fire(x, y, {
  style = DS.RICE_S_BLUE, program = curve, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 4 },
  uniforms = { turn_at = 40, turn_speed = 2.5 },
})
```

- What you leave out keeps the default from the file.
- A name the program does not have, or a value of the wrong kind, is an error when you fire.
- In C#, write whole numbers as `40.0`. A plain `40` does not compile there, because it could be a style as well.

## Steer a group

To change something while the bullets fly, mark the uniform with `: group`, fire the bullets into a group, and set the group's value any time:

```glsl
bullet_type motion;
uniform float spin : group;
void update() { ANGLE += spin; }
```

```csharp
var spiral = BulletProgram.Load(ScriptDirectory + "spiral.bullet");
var family = new ProgramGroup();
for (int i = 0; i < 6; i++)
{
    Shot.Fire(x, y, DS.BALL_S_BLUE, spiral, Shape.Ring(16), Motion.Linear(2, i * 10), group: family);
    yield return Wait.Frames(10);
}
for (int t = 1; t <= 120; t++)
{
    family.Set("spin", Math.Sin(t / 20.0) * 2);      // all six rings turn together
    yield return Wait.Frame;
}
family.DeleteBullets();
```

```lua
local Program = require("@std/bullets/program")
local spiral = Program.load(script.directory() .. "spiral.bullet")
local family = Program.group()
for i = 0, 5 do
  Shot.fire(x, y, { style = DS.BALL_S_BLUE, program = spiral, group = family, shape = Shape.ring{ n = 16 },
    motion = Motion.linear{ speed = 2, angle = i * 10 } })
  task.wait(10)
end
for t = 1, 120 do
  family:set("spin", math.sin(t / 20) * 2)           -- all six rings turn together
  yield()
end
family:deleteBullets()
```

> **Group values are not in a replay.** The script sets them again when the replay plays. So work them out from the frame and from `Stage.Rand`, never from
> a clock or the mouse.

A group ends with its stage.

## Split a bullet

`emit` and `emit_shape` make new bullets. Name the program of the children, or `none` for bullets that just fly straight:

```glsl
bullet_type motion;

uniform style shard_style = "RICE_S_RED";
uniform int   split_at = 45;

void update() {
    SPEED = approach(SPEED, 0.0, 0.08);
    at(split_at) {
        emit_shape(shard_style, POSITION, none, 2.0, ANGLE, 12, 360.0);
        DELETE = true;
    }
}
```

<!-- TODO(visual): screenshot of the split: a ring of bullets, each breaking into twelve. -->

- For children with a program, declare it: `program shard = "shard.bullet";`, and write `shard` in place of `none`. The path is looked up beside this file first.
- **One bullet may make 32 others in a frame.** The rest are dropped without an error. `emit_limit 64;` at the top raises that, up to 256. If bullets seem to be
  missing, look at `BulletProgram.DroppedEmits` / `Program.droppedEmits()`.
- Children are in their parent's group.

## Home on a target

Turn a little each frame, by no more than a limit. That limit is what lets the player get away:

```glsl
bullet_type motion;
uniform float max_turn = 1.5;   // degrees a frame

void update() {
    between(20, 140) {
        if (PLAYER_ALIVE) {
            ANGLE += clamp(angle_diff(ANGLE, angle_to(POSITION, PLAYER_POSITION)), -max_turn, max_turn);
        }
    }
}
```

For a player's shot that chases enemies, aim at `NEAREST_ENEMY` while `HAS_ENEMY` is true, and fire it as the player's:

```csharp
var homing = BulletProgram.Load(ScriptDirectory + "homing.bullet");
Shot.Fire(player.X, player.Y, 2, homing, Shape.Spread(3, 30), Motion.Linear(8, 270), owner: ShotOwner.Player);
```

```lua
local Program = require("@std/bullets/program")
local homing = Program.load(script.directory() .. "homing.bullet")
Shot.fire(player.x, player.y, {
  style = 2, program = homing, owner = Enums.ShotOwner.Player,
  shape = Shape.spread{ n = 3, arc = 30 }, motion = Motion.linear{ speed = 8, angle = 270 },
})
```

## Drive a laser

A program that begins with `bullet_type laser;` works on straight and loose lasers, not on curved ones. Make the laser, then hand it over with `Drive`:

```glsl
bullet_type laser;
uniform float sweep = 0.5;

void update() {
    WARNING = AGE < 60;               // a thin line that does not hurt, for 60 frames
    if (AGE >= 60) { ANGLE += sweep; }
}
```

```csharp
var sweep = BulletProgram.Load(ScriptDirectory + "sweep.bullet");
Shot? beam = Shot.CreateStraightLaser(x, y, 60, length: 500, width: 24, deleteFrame: 240, DS.BEAM_RED, delay: 60);
if (beam is not null) sweep.Drive(beam, new() { { "sweep", 0.25 } });
```

```lua
local Program = require("@std/bullets/program")
local sweep = Program.load(script.directory() .. "sweep.bullet")
local beam = Shot.createStraightLaser(x, y, 60, 500, 24, 240, DS.BEAM_RED, 60)
if beam then sweep:drive(beam, { uniforms = { sweep = 0.25 } }) end
```

`Drive` also starts a `motion` program on a bullet that exists already. A program of the wrong kind is an error.

## Take a bullet over from a script

A program does not call your script. For the one bullet that needs it, stop its program and move it yourself:

```csharp
if (shot.TakeControl())
{
    yield return shot.MoveTo(192, 100, 60);
    shot.Release();                      // the program goes on where it stopped
}
```

```lua
if shot:takeControl() then
  Flow.await(shot:moveTo(192, 100, 60))
  shot:release()                         -- the program goes on where it stopped
end
```

`Release(other)` / `release(other)` starts another program on it, from the beginning.

To change one value, you need not take over. `shot.Speed = 4;` counts from this frame on, and the program goes on from there.

How fast all this is, and why it repeats exactly in a replay, is explained in [How bullet programs are compiled and run](contributing/bullet-program-vm.md).
