# Concepts

## Kinds of script

Every script is a class marked with `[Script(ScriptType.X, ...)]`. The type decides what the engine builds around it:

| `ScriptType` | Derive from | What the engine does |
| --- | --- | --- |
| `Single` | `BossStep` | Runs it as one boss fight on a stage: creates the boss `Enemy` for it (`Boss`), gives it `Life`, runs `Initialize` and `MainLoop`, and ends the stage when the script closes. The stage comes with the default player, the HUD and the default shot sheet. |
| `Plural` | `DanmakufuScript` | Same stage framework, but you build the fight yourself: a `BossScene` holding several `BossStep`s that are played one after another. |
| `Stage` | `DanmakufuScript` | Same stage framework; `MainLoop` is the stage's timeline (enemies, waits, boss fights started with `StartScript`). |
| `Package` | `DanmakufuScript` | A whole game: set `Stage = false` in the attribute. It has no stage of its own - it draws its own title and end screens with render objects and starts stages with `StartStage`. |
| `Player` | `PlayerScript` | A playable character. Listed on the player-select screen; the stage loads the chosen one next to the stage script. |

The attribute carries what the old `#Title[...]`, `#Text[...]`, `#Image[...]`, `#ReplayName[...]`, `#ID[...]`,
`#Background[...]`, `#System[...]` and `#Player[...]` header lines did. See `ScriptAttribute` in the
[reference](api-reference.md#script-classes). `Background` currently only has an effect for the default IceMountain
background (a path containing `IceMountain` switches it on); `System` is metadata. Draw any other background with render
objects in your script.

A DLL can hold any number of scripts. A script that wants to start another one can only do so by type (`new MyChild()`), so the
two need to be in the same assembly or one project must reference the other.

## The frame loop

The game runs at 60 frames per second, and everything in a script is counted in frames. In one frame of a stage:

1. The stage's events from the previous frame are delivered (see [Events](#events)).
2. Every task of every running script advances by one step.
3. The engine moves shots, enemies and the player, resolves collisions and removes what left the screen. This produces the
   events for the next frame.
4. Everything is drawn.

So a shot a script creates in frame *n* is moved and collision-tested at the end of frame *n*, and a hit it causes is reported
to your handlers at the start of frame *n+1*.

### Tasks

A script's body is a coroutine: a C# iterator method that returns `IEnumerable<object?>`. Each `yield return null;` ends the
frame for it; the next frame it continues after the `yield`.

```csharp
public override IEnumerable<object?> MainLoop()
{
    while (true)
    {
        Shot.CreateA1(x, y, 3, 90, DS.BALL_S_RED, 10);
        yield return Frames(30);          // wait 30 frames
    }
}
```

- `yield return Frames(n);` waits `n` frames. In general you can `yield return` another routine (any
  `IEnumerable<object?>`): it runs as part of the same task until it finishes, then the task carries on. That is how a task
  calls a helper that waits. **Forgetting the `yield return` in front of such a call does nothing**: the routine is created
  but never run.
- `AddTask(routine)` starts a new task that runs alongside the others. Tasks run in the order they were created, and a task
  added during a frame starts on the next frame.
- `MainLoop` is the script's first task. It runs once and is not called again every frame - write the loop yourself.
- Statements before the first `yield` run in the first frame; code after the last one runs and the task ends.
- A script is finished when `MainLoop` and every task it started have ended. `CloseScript()` ends all of them at the end of
  the current frame; `CloseStage()` ends the whole stage immediately.
- Cleanup: when a script is closed, its tasks are disposed, so a `try { ... } finally { ... }` around the body of a routine
  runs its `finally` block. That is the replacement for the old `@Finalize`.
- A task that throws is logged and ends; the rest of the script keeps going.

### Starting other scripts

`StartScript(new Child())` runs another script alongside this one with its own tasks and its own `ScriptDirectory`, and returns a
`ChildScript` you can poll (`IsClosed`) or stop (`Close()`). `StartStage(script, replay, player)` plays a script as a
complete stage (default player, HUD, boss scene) and returns a `StageRun` you can poll (`IsFinished`, `Result`) or end
(`Terminate()`); packages use it. Only one stage can run at a time.

## Boss fights

A `BossStep` answers the questions the scene used to ask through `@Event`: `Life`, `Lives` (several bosses), `TimerSeconds`,
`IsSpell`, `SpellScore`, `IsLastSpell`, `IsDurable`, `RequireAllDown`. They are virtual properties; override the ones you
need. The scene creates one `Enemy` per entry of `Lives` and exposes them as `Bosses` (and `Boss` for the first).

A step ends when its bosses are down (life 0 or deleted) *and* the script has deleted them. The usual ending is:

```csharp
Boss.Delete();
CloseScript();
yield break;
```

Hit circles are not permanent: `SetIntersectionCircleToShot` (where the player's shots hurt the boss) and
`SetIntersectionCircleToPlayer` (what hurts the player on contact) are valid for the current frame only, so call both every
frame.

A step can become a spell card by returning `true` from `IsSpell` or by calling `StartSpell()` later. The scene then runs
the spell timer, announces it on the HUD and awards `SpellScore` (shrinking with the clock unless `IsDurable`) when the
player neither dies nor bombs during the step. `BossScene` also exposes what the HUD shows (`TimerSeconds`, `SpellScore`,
`ShootdownCount`, `BombCount`, `RemainingSteps`, ...) and the events `SpellStarted`, `SpellGained` and `StepEnded`.

A `Plural` script builds the fight like this (see `managed/Scripts/ExRumia/ExRumiaStage.cs`):

```csharp
_scene = new BossScene();
_scene.Add(0, new FirstAttack());      // steps with the same group number are fought together, in order
_scene.Add(0, new TheSpellCard());     // the next group starts when the previous one is finished
AddTask(_scene.Run());
// ... in MainLoop: while (!_scene.IsDeleted) yield return null;
```

## Events

The stage tells scripts what happened through virtual methods of `StageEventHandler`, which `DanmakufuScript`,
`BossStep` and `PlayerScript` all derive from. Override the ones you care about. The running stage script, the active boss
step and the player script each get every event.

| Method | When |
| --- | --- |
| `OnGraze(shotHandle, x, y)` | the player grazed an enemy shot (once per shot) |
| `OnPlayerHit(hitObject)` | the player was hit and the deathbomb window opened |
| `OnPlayerShootdown()` | the window ran out: a life was lost |
| `OnPlayerRebirth()` | the player is back after losing a life |
| `OnPlayerSpell()` | the Bomb key started a bomb; the stock is already reduced. A player script performs the bomb and calls `Player.EndSpell()` |
| `OnShotDeleted(effect, shotDataId, x, y)` | an enemy shot ended, and how (`ShotDeleteEffect`) |
| `OnPlayerShotDeleted(shotHandle, shotDataId, hitObject, x, y)` | a player shot ended; `hitObject` is -1 if it just ran out |
| `OnItemGet(itemHandle, type, x, y)` | the player touched an item |
| `OnItemCollect(itemHandle, type, collectType, parameter)` | an item started flying to the player |
| `OnItemCancel(itemHandle, type, cancelType)` | an item was cancelled |

Events arrive at the start of the frame after they happened, all together, before any task runs. A handler that throws is
logged and does not stop the stage.

## Coordinates, angles and units

- **Stage coordinates.** Shots, enemies, the player and objects in the world layer use the playfield's own coordinates:
  (0, 0) is the top-left corner of the playfield and y grows downward. The default playfield is 384 x 448 pixels
  (`Stage.FrameWidth`, `Stage.FrameHeight`, `Stage.Frame`); it sits at (32, 16) on the 640 x 480 screen.
- **Screen coordinates.** Objects in the `Background` and `Stage` layers use the 640 x 480 screen.
- **Angles are degrees**, as in the old language. For movement, 0 points right and angles grow clockwise on screen, so 90 is
  straight down. `Deg.Sin`, `Deg.Cos`, `Deg.Atan2` ... work in degrees so ported math stays unchanged; `System.Math` works
  in radians.
- **Speed** is pixels per frame, acceleration pixels per frame squared, angular velocity degrees per frame.
- **Time** is frames (60 per second). Boss timers are in seconds in the API (`TimerSeconds`) and counted in frames inside.
- **Numbers.** Positions and speeds of the stage objects are `float` in method arguments and `double` in properties and
  the pattern API. C# will not convert `double` to `float` silently, so add `(float)` where a call asks for one.

## Drawing

### Layers and sub-layers

Every render object has a `Layer` and a `SubLayer`:

| `RenderLayer` | Coordinates | Drawn |
| --- | --- | --- |
| `Background` | screen | first, behind the playfield (the HUD frame art lives here) |
| `World` (default) | playfield for 2D, the [camera](api-reference.md#camera-fog-and-render-to-texture) for 3D | second, clipped to the playfield |
| `Stage` | screen | last, on top of everything |

Inside a layer, objects are drawn in ascending `SubLayer` order. The engine draws its own objects in the world layer at fixed
sub-layers, and yours are ordered relative to them:

| Sub-layer (world) | What |
| --- | --- |
| 10 | items |
| 20 | enemy and player shots |
| 30 | the player |
| 40 | enemies |

`SubLayer` defaults to 0, which is behind everything of the engine's. Put effects that belong over the shots at 41 or more
and background art below 10. The old float render priority has no direct equivalent; the
[porting guide](porting-from-dnh.md#drawing-order) has a conversion rule.

### Objects

Render objects (`Sprite2D`, `Sprite3D`, `SpriteList2D`, `Primitive2D`, `Primitive3D`, `ParticleList2D`, `ParticleList3D`,
`Mesh`, `Text`, `Trajectory3D`) derive from `DanmakufuObject`, which holds the transform, color, alpha, blend mode, layer and
visibility they share. The stage objects (`Shot`, `Enemy`, `Item`, `Player`, `SpellArea`) derive from `StgObject`, which holds
position, speed, angle and the movement API. The two families live in separate handle spaces; a `StgObject` can have a
texture and a source rectangle (`SetTexture`, `SetSourceRect`, `SetDestRect`) but is otherwise not a `DanmakufuObject`.

Lifetime:

- Creating an object creates it in the engine; `Delete()` removes it. **Dropping the C# reference does not delete it.**
- Objects are not deleted when the script that created them ends. They are removed when the stage ends (or when you delete
  them). A boss step should delete its bosses; a looping task should delete its sprites when it is done.
- `Position`, `Angle`, `Scale`, `Color`, ... of render objects are remembered on the C# side. `Position` and the other
  vector properties are structs: assign the whole value (`obj.Position = new Vector3(x, y, 0)`), you cannot assign to
  `obj.Position.X`.
- `SetTexture` takes a path, or the name of a render target (`RenderTexture.Reserved(0)`).

## Replays and determinism

Every stage records the keys that were pressed and the seed of the stage's random generator. Playing a replay re-runs the
script from frame 0 with the same seed and keys, so it has to do the same thing as the first run. In a script that means:

- Use `Stage.Rand` / `Stage.RandInt` for randomness, not `System.Random`, and do not touch `Stage.RandSeed`.
- Do not branch on the clock, the machine, files or anything else that can differ between runs.
- Count frames, not time.
- Keep state in the script's fields or in `CommonData`.

A replay that drifts apart from what was recorded is the sign of a script that breaks one of these.

## Data that outlives a script

`CommonData` holds named values (a number, a bool, a string or an `object[]` of those) in named areas. Everything in the
process sees it, so a package script can hand values to its stages, and an area can be saved to a file and loaded back.
Read with `CommonData.Get<T>(key, fallback)`: a missing key or a value of another type gives the fallback, and a stored number
converts to `int`, `float` or `long` on request. The file format is the engine's own; files of the old engine can not be
loaded.

## Paths and assets

- Paths are relative to the engine's folder (the one with the executable), like `script/MyScript/boss.png`. `/` and `\` both
  work.
- `ScriptDirectory` is the folder of the script's DLL in that form, ending with `/`; use it for the script's own assets.
  `[Script(Image = "./preview.png")]` is relative to the DLL's folder, other `Image` paths to the engine's folder.
- On Linux, file names are case sensitive. The engine accepts `\` and finds a file whose name differs only by case, but it logs a
  warning when it has to; fix the spelling.
- Textures and sounds are loaded when first used and cached. `Sound.Preload` loads a sound ahead of time.

## Threads

Scripts run on the engine's main thread, one frame at a time, and the engine's functions must only be called from it. Do not
start threads or use `async` that continue into engine calls; use tasks.
