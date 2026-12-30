---
id: DOC-061
title: "Port a .dnh script"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [concepts/tasks-and-frames.md, reference/dnh-functions.md]
related: [reference/dnh-functions.md, guides/fire-bullets.md]
---

<!-- page: DOC-061 -->
# Port a .dnh script

**Goal:** a script of the original Danmakufu ph3, rewritten in C# or Luau, that plays the same.

**You need** the original script, a project or folder to write in ([C#](csharp/getting-started.md), [Luau](luau/getting-started.md)), and to know how to
[fire bullets](guides/fire-bullets.md).

The old language does not run here, and there is no converter. You rewrite the script by hand. A boss attack is usually shorter afterwards.

## Check what is not available

Do this before anything else. Look up the functions your script uses in [Old functions and their replacements](reference/dnh-functions.md), and above all in its
list of what is [not available](reference/dnh-functions.md#not-available).

These need more than a translation:

- **Shaders.** They were HLSL, and have to be written again in the [shader language](shaders.md).
- **Scripts that read raw keys or the mouse** to decide something in the stage. That breaks replays here too; use
  [input actions](guides/players.md#read-and-rebind-input-actions).
- **Shot and item sheets** (`#UserShotData`). [Convert them](reference/shot-item-sheets.md#convert-a-ph3-sheet) with a tool; nothing is written by hand.
- **`.mqo` models.** [Convert them](guides/3d-backgrounds.md#convert-an-old-mqo-model).
- **Scripts that send each other events** with `NotifyEvent`. Use [signals of your own](guides/events.md#make-your-own-signals).

## Pick the script kind

| Old header | C# | Luau |
| --- | --- | --- |
| `#TouhouDanmakufu[Single]` | a class derived from `BossStep`, `ScriptType.Single` | `--@kind single`, a class made with `BossStep.define` |
| `[Plural]` | `Scene<...>` that returns `BossScene.Fight(...)` | `--@kind plural`, `BossScene.fight { ... }` |
| `[Stage]` | `DanmakufuScript`, `ScriptType.Stage` | `--@kind stage` |
| `[Player]` | `PlayerScript` | `--@kind player` |
| `[Package]` | `DanmakufuScript`, `ScriptType.Package`, `Stage = false` | `--@kind package`, `--@stage false` |

## Translate the structure

```text
 old                                    C#                                      Luau
 #Title["Rain"]                         [Script(..., Title = "Rain")]           --@title Rain
 @Event
   EV_REQUEST_LIFE       -> 1500        override double Life => 1500            define{ life = 1500,
   EV_REQUEST_TIMER      -> 60          override double TimerSeconds => 60        timer = 60,
   EV_REQUEST_IS_SPELL   -> true        override bool IsSpell => true             spell = true,
   EV_REQUEST_SPELL_SCORE-> 100000      override long SpellScore => 100000        bonus = 100000 }
 @Initialize { TFire; }                 Initialize() { AddTask(Fire()); }       initialize: task.spawn(fire)
 @MainLoop   { ...; yield; }            MainLoop() with a loop of its own       mainLoop with a loop of its own
 task TFire  { loop { ...; yield; } }   IEnumerable<Yield> Fire() { ... }       local function fire() ... end
 loop(30) { yield; }                    yield return Wait.Frames(30);           task.wait(30)
 EV_GRAZE in @Event                     Events.Graze.Connect(...)               Events.graze:connect(...)
```

1. Turn the header into the `[Script]` attribute or the `--@` lines.
2. Turn the boss's answers in `@Event` into members of the step.
3. **Write out the main loop.** The old `@MainLoop` was called every frame. The new one runs once, so it needs a loop and its waits. Often it only waits for the boss
   to be down.
4. Turn each `task` into a routine, started with `AddTask` / `task.spawn`.
5. Turn frame counters into waits: `if(frame == 60) { ...; frame = 0; }` is a loop with a wait of 60.

## Translate the calls

Take the tables of [Old functions and their replacements](reference/dnh-functions.md) and go through the script from top to bottom. In C#, the tooltip of each
member names the old function, so you can also search the editor for the old name.

Three families change the most:

- **Shots.** A loop of `CreateShotA1` calls becomes one `Shot.Fire` with a shape and a motion. `ObjMove_AddPatternA1` and its relatives become `After`.
- **Hit areas.** `ObjEnemy_SetIntersectionCircleToShot` and the like were called every frame. Now you [attach the shapes once](guides/hit-areas.md).
- **Drawing order.** Priority numbers become [named layers](guides/draw-layers.md).

Keep the old variable names while you translate. It makes comparing easier. Rename them when it works.

## Worked example: SampleA02

The original fires five shots at the player every second:

```text
#TouhouDanmakufu[Single]
#Title["SampleA02"]
#include "script/default_system/Default_ShotConst.txt"

let frame = 0;
@Initialize { SetLife(500); ... }
@MainLoop
{
    if(frame == 60)
    {
        let angleToPlayer = atan2(GetPlayerY - GetEnemyY, GetPlayerX - GetEnemyX);
        ascent(i in -2..3) { CreateShotA1(GetEnemyX, GetEnemyY, 3, angleToPlayer + i * 15, DS_RICE_S_BLUE, 30); }
        frame = 0;
    }
    frame++;
    yield;
}
```

In C#, the counter becomes a wait, and the `ascent` loop a shape: five shots over 60 degrees, aimed.

```csharp
[Script(ScriptType.Single, Title = "SampleA02")]
public sealed class SampleA02 : BossStep
{
    private static readonly Shape Fan = Shape.Spread(5, 60);

    public override double Life => 500;

    public override void Initialize() => AddTask(Work(), owner: Boss);

    public override IEnumerable<Yield> MainLoop()
    {
        yield return Boss.Defeated;
        Boss.Delete();
        CloseScript();
    }

    private IEnumerable<Yield> Work()
    {
        yield return Boss.MoveTo(192, 60, 60);
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));
        while (true)
        {
            yield return Wait.Frames(60);
            Shot.Fire(Boss.X, Boss.Y, new BulletStyle(DS.RICE_S_BLUE, Delay: 30), Motion.Linear(speed: 3, aim: true), Fan);
        }
    }
}
```

In Luau:

```lua
--@kind single
--@title SampleA02

local BossStep = require("@std/game/bossscene").BossStep
local Collider = require("@std/game/collider")
local DS = require("@std/bullets/ds")
local Flow = require("@std/core/flow")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Shot = require("@std/bullets/shot")

local FAN = Shape.spread{ n = 5, arc = 60 }
local SampleA02 = BossStep.define({ life = 500 })

function SampleA02:initialize() self.boss:spawn(self.work, self) end

function SampleA02:mainLoop()
  Flow.await(self.boss.defeated)
  self.boss:delete()
  script.close()
end

function SampleA02:work()
  local boss = self.boss
  Flow.await(boss:moveTo(192, 60, 60))
  boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }
  while true do
    task.wait(60)
    Shot.fire(boss.x, boss.y, { style = DS.RICE_S_BLUE, delay = 30, shape = FAN, motion = Motion.linear{ speed = 3, aim = true } })
  end
end

return SampleA02
```

The engine's own port of it is in `script/sample/SampleA02.lua`, among the [samples](reference/samples.md).

## Compare with the original

1. Start the script. When you change it, build it (C#) or save it (Luau), and the stage starts again.
2. Play the first minute beside the original. Compare in this order: how many shots, their angles, their timing, what covers what.
3. Turn on [the hit areas](guides/hit-areas.md#show-every-hit-area) and compare them.
4. Record a replay and watch it. If it goes differently, something depends on chance or time that is not recorded
   ([Determinism and replays](concepts/determinism.md)).
5. Where you had to work around something that is missing, write a comment with what the original did.

## Pitfalls

- **Damage rates are 0 to 1, not 0 to 100.** `ObjEnemy_SetDamageRate(obj, 10, 10)` becomes `SetDamageRate(0.1, 0.1)`. If you leave a 100, the enemy takes a
  hundred times the damage. Scripts for a late ph3sx use 1 already. Volumes and pans change in the same way.
- **Tasks run in the order they were made.** The original walked through them backwards. It matters when two tasks change the same thing in the same frame. A task
  you start still runs at once up to its first wait, as before.
- **Luau counts from 1.** `ascent(i in 0..n)` is `for i = 0, n - 1`, but the first element of a list is `list[1]`. C# arrays start at 0, like the old ones.
- **Angles are in degrees** in the library, but `Math.Sin` and `math.sin` take radians. Use `MathDeg.Sin` and `Deg.sin`.
- **Random numbers:** `rand` becomes `Stage.Rand` / `Stage.rand`. Any other generator breaks replays.
- **`ObjSprite2D_SetDestCenter` and rectangles:** a sprite without rectangles shows the whole texture, to the right and down from its position.
- **A loop without a wait** hangs the game in C#. In Luau it is stopped with an error.
- **Objects go away by themselves.** Test `IsDeleted` / `isDeleted` before you use one you kept, or give the task to the object.
