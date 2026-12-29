# Porting scripts from Danmakufu (.dnh)

The old script language and its VM are gone. A script written in it does not run here and there is no converter; you rewrite it in
C# against `Danmakufu.Host` ([Getting started with C#](csharp/getting-started.md), [API reference (C#)](csharp/api/README.md)) or
in Luau against the library in `script/stdlib` (`require("@std/...")`, [API reference (Luau)](luau/api/README.md)). This page is
the guide for doing that, in either language. In C#, the tooltip of each member names the old function it replaces, so the editor's
search finds most of them.

Both libraries are a **partial** port of the old function list: they cover what the bundled ph3sx samples, the ExRumia package and the
default player use, which is most of what ordinary boss, stage and player scripts need. [Not available](#not-available-and-what-to-do-instead)
lists the gaps known so far, with a workaround. Read it before you start. A dash (-) in a table means the language has no such call in
the engine's library.

## The mental model

| Old language | C# | Luau |
| --- | --- | --- |
| A text file with a header (`#TouhouDanmakufu[Single]`, `#Title[...]`) | A class with `[Script(ScriptType.Single, Title = "...")]` in a project that builds a `.dll` | A file that starts with `--@kind single`, `--@title ...` comment lines |
| `#include "..."` | other source files of the project, other projects or packages; `DS_*` shot constants are `DS.*` | `require("./other")` (relative), `require("@std/x")` (library); `DS_*` shot constants are `DS.*` from `@std/ds` |
| `@Initialize`, `@MainLoop`, `@Event`, `@Finalize` | `Initialize()` and `MainLoop()` overrides; events are signals in `Events`; no finalizer (`using` and `finally` in a task) | A returned table with `initialize(self)` and `mainLoop(self)`; events are signals in `@std/events`; no finalizer (clean up at the end of `mainLoop`) |
| `@MainLoop` runs again every frame | `MainLoop` runs once as a task: you write the `while (true)` and the `yield return Wait.Frame;` | `mainLoop` runs once as a task: you write the `while true do` and the `yield()` |
| Objects are numbers (IDs) | Objects are typed C# objects (`Shot`, `Enemy`, `Sprite2D` ...) | Objects are Lua tables; the "ID" is the reference |
| `ObjXxx_DoThing(obj, ...)` | `obj.DoThing(...)`, or a property (`obj.X = 10`) | `obj:doThing(...)`, or a property (`obj.x = 10`) |
| `task`, `yield;`, `wait(n)` | an iterator started with `AddTask(...)`, `yield return Wait.Frame;`, `yield return Wait.Frames(n);` (or `async DanmakuTask` and `await`) | `task.spawn(fn, ...)`, `yield()`, `task.wait(n)` - any function can wait, there is no special syntax |
| Every number is a double | Typed numbers: the engine's API is mostly `float` and `double`, counts are `int` | Every number is a double (and `//` is the integer division); use `math.fround` where float rounding matters |
| `CreateShotA1(...)` in a loop, one bullet per call | `Shot.Fire(x, y, style, motion, shape)`: one call for a ring or a fan, returns the shots | `Shot.fire(x, y, { style, delay, shape, motion })`: one call for a ring or a fan, returns the shots |
| A Single script creates its own boss `ObjEnemy` | The boss scene creates it: `Boss` exists in `Initialize` | The boss scene creates it: `self.boss` exists in `initialize` |

## Workflow

1. **Triage.** Check the functions the script uses against [Not available](#not-available-and-what-to-do-instead). Shader scripts,
   scripts that read raw keys or the mouse, and scripts that build shots by hand with `ObjShot_Create` need more than a translation.
2. **Pick the kind.** `#TouhouDanmakufu[Single]` becomes a boss step (C#: a class deriving from `BossStep`, `ScriptType.Single`;
   Luau: `--@kind single`, a `BossStep` class); `Plural` plays a boss scene of steps (`BossScene.Fight(...)` / `BossScene.fight{...}`);
   `Stage`, `Package` and `Player` are the kinds of the same names (a package with `Stage = false` / `--@stage false`). See the
   [`--kind` table](csharp/getting-started.md#your-own-script-the-project-template) for C# and [Kinds of script](luau/guide.md#kinds-of-script)
   for Luau.
3. **Translate the structure**: the header to `[Script(...)]` or `--@` lines, the boss answers of `@Event` (`EV_REQUEST_LIFE`, `_TIMER`,
   `_IS_SPELL`, ...) to members of the step (C#: override `Life`, `TimerSeconds`, `IsSpell`, `SpellScore`; Luau: the fields `life`,
   `timerSeconds`, `isSpell`, `spellScore`, or `BossStep.define(base, { life = ..., timer = ..., bonus = ... })`), `@Initialize` to
   `Initialize` / `initialize`, `@MainLoop` to the main loop with its loop and its waits written out. Each old `task` becomes a routine
   started with `AddTask` / `task.spawn`.
4. **Translate the calls** with the tables below. Keep the old names while you do; rename afterwards.
5. **Run and compare.** Rebuild (C#) or save (Luau): the stage restarts on the new code. Compare the first minute against the original:
   shot counts, angles, timing and drawing order are the usual differences.
6. **Fix the leftovers.** Anything marked missing that you worked around gets a comment saying what the original did.

## Worked example: Sample A02

The original (a boss that fires five shots aimed at the player every second):

```
#TouhouDanmakufu[Single]
#Title["SampleA02"]
#Text["SampleA02: 5-way aimed at the player"]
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

In C#, the boss step owns the loop, and the frame counter becomes a wait:

```csharp
using Danmakufu.Host;

namespace SampleA02;

[Script(ScriptType.Single, Title = "SampleA02", Text = "SampleA02: 5-way aimed at the player")]
public sealed class SampleA02 : BossStep
{
    // the ascent loop becomes a shape: 5 shots over 60 degrees around the line to the player
    private static readonly Shape Fan = Shape.Spread(5, 60);

    public override double Life => 500;

    public override IEnumerable<Yield> MainLoop()
    {
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));
        while (Boss.Life > 0)
        {
            yield return Wait.Frames(60);
            Shot.Fire(Boss.X, Boss.Y, new BulletStyle(DS.RICE_S_BLUE, Delay: 30), Motion.Linear(speed: 3, aim: true), Fan);
        }
    }
}
```

In Luau (`script/sample/SampleA02.lua` is the real file; `SampleBoss.lua` there makes the boss fly in and attaches its hit shapes):

```lua
--@kind single
--@title SampleA02
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Shot = require("@std/shot")
local Motion = require("@std/motion")
local Shape = require("@std/shape")

local SampleA02 = Class.define(SampleBoss)
local FAN = Shape.spread{ n = 5, arc = 60 }
function SampleA02.new() return setmetatable({ frame = 0 }, SampleA02) end

function SampleA02:attack(ex, ey)
  if self.frame == 60 then
    -- the ascent loop becomes a shape: 5 shots over 60 degrees around the line to the player
    Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, delay = 30, shape = FAN, motion = Motion.linear{ speed = 3, aim = true } })
    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA02
```

## Language

| Old | C# | Luau |
| --- | --- | --- |
| `let x = 1;` / `var x = 1;` | `var x = 1;` (or a type: `double x = 1;`) | `local x = 1` |
| `if(a) { } else if(b) { } else { }` | the same | `if a then ... elseif b then ... else ... end` |
| `loop { }`, `loop(n) { }`, `while(c) { }` | `while (true) { }`, `for (int i = 0; i < n; i++) { }`, `while (c) { }` | `while true do ... end`, `for _ = 1, n do ... end`, `while c do ... end` |
| `ascent(i in 0..n) { }` | `for (int i = 0; i < n; i++) { }` | `for i = 0, n - 1 do ... end` (the old range excludes `n`; Lua's includes it) |
| `descent(i in 0..n) { }` | `for (int i = n - 1; i >= 0; i--) { }` | `for i = n - 1, 0, -1 do ... end` |
| `alternative(x) case(1) { } others { }` | `switch (x) { case 1: ...; break; default: ...; break; }` | `if x == 1 then ... else ... end` |
| `a ~ b` (concatenate), `length(a)` | `a + b` (strings), `[.. a, .. b]` (collections); `a.Length` / `a.Count` | `a .. b`, `#a` |
| `a[i]` (arrays start at 0) | `a[i]` (arrays start at 0) | `a[i + 1]` (tables start at 1) |
| `a == b`, `a != b`, `!a`, `a && b` | the same | `a == b`, `a ~= b`, `not a`, `a and b` |
| `sin(x)`, `cos(x)`, `atan2(y, x)` in degrees | `MathDeg.Sin`, `MathDeg.Cos`, `MathDeg.Atan2` (`float`; `Deg` on `double`); `Math.Sin` takes radians | `Deg.sin`, `Deg.cos`, `Deg.atan2` from `@std/deg`; plain `math.sin` takes radians |
| `rand(a, b)`, `rand_int(a, b)` | `Stage.Rand(a, b)`, `Stage.RandInt(a, b)` (not `System.Random`: replays need the stage's seeded generator) | `Stage.rand(a, b)`, `Stage.randInt(a, b)` (`math.random` is removed: replays need the stage's seeded generator) |
| `function f(a) { return a; }` | a method: `double F(double a) => a;` | `local function f(a) return a end` |
| `wait(n)` | `yield return Wait.Frames(n);` (or `await Wait.Frames(n);`) | `task.wait(n)` |

## Script structure and events

| Old | C# | Luau |
| --- | --- | --- |
| `#Title`, `#Text`, `#Image`, `#BackGround`, `#System`, `#Player`, `#ReplayName` | `[Script(Title = ..., Text = ..., Image = ..., Background = ..., System = ..., Players = ..., ReplayName = ...)]`; `Id` names a script for `Players` lists | `--@title`, `--@text`, `--@image`, `--@background`, `--@system`, `--@players`, `--@replayName`; `--@id` names a script for `--@players` lists |
| A `#System` script that draws its own interface | `[Script(CustomHud = true)]`, and draw it from the stage; for a package, one `Hud` for all its stages (`#System` is read but not run) | `--@customHud true`, and draw it from the stage; for a package, one `hud` for all its stages (`--@system` is read but not run) |
| `@Event` with `EV_REQUEST_LIFE` and friends | override `Life`, `Lives`, `TimerSeconds`, `IsSpell`, `SpellScore`, `IsLastSpell`, `IsDurable` on the step | set `life`, `lives`, `timerSeconds`, `isSpell`, `spellScore`, `isLastSpell`, `isDurable` on the step |
| `EV_START_BOSS_SPELL`, `EV_TIMEOUT`, `EV_GAIN_SPELL`, `EV_END_BOSS_STEP` | `OnSpellStarted`, `OnTimeout`, `OnSpellGained`, `OnStepEnded` on the step ([boss events](csharp/the-stage.md#what-happens-in-a-boss-fight)) | - (`BossScene.fight` returns how each step ended: `{ step, spell, captured, bonus }`) |
| The other events: `EV_PLAYER_SHOOTDOWN`, `EV_GRAZE`, ... | signals: `Events.PlayerShootdown`, `Events.Graze`, ...; connect in `Initialize` | signals: `Events.playerShootdown`, `Events.graze`, ...; connect in `initialize` |
| `NotifyEvent`, `EV_USER` events between scripts | a `Signal` of your own, static in one DLL (a player and a stage, in separate DLLs, share values through `CommonData` only) | a `Signal.new()` of your own, shared through a module |
| `CloseScript(GetOwnScriptID())`, `CloseStgScene()` | `CloseScript()`, `CloseStage()` | `script.close()`, `Stage.closeStage()` |
| `LoadScript` + `StartScript` + `IsCloseScript` | `StartScript(new Child())` and `child.IsClosed` | `Script.start(table)` and `child:isClosed()` |
| The magic circle of a spell card (`Default_System_MagicCircle.txt`, part of the default system) | the script's own: copy `MagicCircle.cs` from ExRumia or the `plural` template, and `AddTask(MagicCircle.Run(Scene))` in the step | the script's own: copy `MagicCircle.lua` from `template/`, and `task.spawn(MagicCircle.run, self.scene)` in the step |
| `ObjEnemyBossScene_Create` / `_Add` / `_LoadInThread` / `_Regist` | `BossScene.Fight(step, step, ...)`, played with `PlayScene` / `StartScene` from a `Scene<T>` | `BossScene.new()`, `scene:add(group, step)`, `task.spawn(scene.run, scene)`, or `BossScene.fight { step, step }` |
| `InitializeStageScene` / `SetStageMainScript` / `StartStageScene` / `GetStageSceneState` / `GetStageSceneResult` / `TerminateStageScene` / `PauseStageScene` | `StartStage(script, replay, player)` and the run's `IsFinished`, `Result`, `Terminate()`, `Paused` (await it for its result) | `Stages.start(path, options)` and the run's `isFinished()`, `result()`, `terminate()`, `setPaused()` |
| The score, graze, points, lives, bombs and power going on into the next stage (the original did it by itself; the place of the player goes along too here) | `StartStage(..., carry: previous.EndState)` | `Stages.start(path, { carry = previous:endState() })` |
| A game over (continue / retry / title) or stage clear screen over the stopped stage | `StartStage(..., holdWhenOver: true)`, then `run.Continue(lives)` or `run.Close()` | `Stages.start(path, { holdWhenOver = true })`, then `run:continue(lives)` or `run:close()` |
| The title, end, pause, replay save and replay select screens | `TextMenu`, `ReplayScenes`, `PauseScreen`, `Transition` (see `managed/Scripts/ExRumia`) | `TextMenu`, `ReplayScenes`, `Pause`, `Transition` (see `script/ExRumia/ExRumiaPackage.lua`) |

The stage events, with the C# and Luau name of each and its old `EV_*`, are in [Stage events](engine.md#stage-events).

## Functions by family

| Family | Old | C# | Luau |
| --- | --- | --- | --- |
| Stage info | `GetScore`, `AddScore`, `GetGraze`, `GetPoint`, `GetStgFrameWidth` ... | `Stage.Score`, `Stage.AddScore(n)`, `Stage.Graze`, `Stage.Point`, `Stage.FrameWidth`, `Stage.Frame` | `Stage.getScore()`, `Stage.addScore(n)`, ..., `Stage.frameWidth()`, `Stage.frame()` |
| Player | `GetPlayerX`, `GetPlayerY`, `GetPlayerLife`, `GetPlayerState` ... | `Player.Current.X`, `.Y`, `.Life`, `.State` (a `PlayerState`) | `Player.current().x`, `.y`, `.life`, `.state` (an `Enums.PlayerState`) |
| Shots | `CreateShotA1`, `A2`, `B1`, `CreateLooseLaserA1`, `CreateStraightLaserA1`, `CreateCurveLaserA1`, `CreatePlayerShotA1` | `Shot.Fire(x, y, style, motion, shape)` (A1: `Motion.Linear(speed, angle)`; A2: `Motion.Accel(speed, angle, accel, max, spin)`; B1: `Motion.Linear` with the velocity's speed and angle), `Shot.CreateLooseLaser`, `CreateStraightLaser`, `CreateCurveLaser`, `CreatePlayerShot` | `Shot.fire(x, y, { style, delay, shape, motion })` (A1: `Motion.linear{ speed, angle }`; A2: `Motion.accel{ speed, angle, accel, max, spin }`; B1: `Motion.linear` with the speed and angle of the velocity), `createLooseLaser`, `createStraightLaser`, `createCurveLaser`, `createPlayerShot` |
| Shot cleanup | `DeleteShotInCircle`, `GetShotCount`, `GetShotIdInCircleA1`, `GetAllShotID` | `Shot.DeleteInCircle`, `Shot.Count`, `Shot.InCircle`, `Shot.All` | `Shot.deleteInCircle`, `Shot.count`, `Shot.inCircle`, `Shot.all` |
| Cameras | `SetCameraYaw/Pitch/Roll`, `SetCameraMode`, `SetCameraPosLookAt`, `SetCameraPerspectiveClip`, `GetCameraX/Y/Z`, `GetCameraViewMatrix` ...; `Set2DCameraFocusX/Y`, `Set2DCameraAngleZ`, `Set2DCameraRatio/X/Y`, `Reset2DCamera`, `Get2DCamera*` | `Camera.Yaw`, `Pitch`, `Roll`, `Camera.SetMode`, `SetLookAt`, `SetPerspectiveClip`, `Camera.Position`, `ViewMatrix` ...; `Camera2D.Focus`, `AngleZ`, `Ratio`, `Camera2D.Reset()` | `Camera.setYaw/setPitch/setRoll`, `Camera.setMode(Camera.Mode.LookAt)`, `Camera.setLookAt`, `Camera.setPerspectiveClip`, `Camera.getPosition()`, `Camera.getViewMatrix()` ...; `Camera2D.setFocus/setFocusX/setFocusY`, `Camera2D.setAngleZ`, `Camera2D.setRatio/X/Y`, `Camera2D.reset()`, `Camera2D.getFocus()` ... (`@std/camera`) |
| Collisions | `ObjCol_IsIntersected`, `ObjCol_GetIntersectedCount`, `ObjCol_GetListOfIntersectedEnemyID`, `ObjCol_GetListOfIntersectedShotID`, `IsIntersected_Obj_Obj`, `IsIntersected_Obj_Obj_All` | `obj.IsIntersected`, `IntersectedCount`, `IntersectedEnemies()`, `IntersectedShots(owner)`, `a.Intersects(b)`, `a.IntersectsAll(b)` | `obj.isIntersected`, `obj.intersectedCount`, `obj:intersectedEnemies()`, `obj:intersectedShots(owner)` (objects, not ids), `a:intersects(b)`, `a:intersectsAll(b)` on any stage object |
| Curve laser nodes | `ObjCrLaser_AddNode`, `_SetNode`, `_GetNodePointerList`, `_GetNodePosition`, `_GetNodeAngle`, `_SetNodeColor`, `_SetTipDecrement` ... | `laser.AddNode(...)`, `SetNode`, `Nodes`, `GetNode(i)` (a `LaserNode`), `SetNodeColor`, `SetTipDecrement` ... | `laser:addNode(x, y, angle, color, width)`, `laser:setNode(i, ...)`, `laser:nodes()`, `laser:getNode(i)` (a table with `x`, `y`, `angle`, `widthScale`, `color`), `laser:setNodeColor(i, argb)`, `laser.tipDecrement` ... |
| Shot instances | `ObjShot_SetDelay`, `_SetGraphic`, `_FadeDelete`, `_ToItem`, `_SetFrameDeleteType`, `_SetSpellFactor`, `_SetGrazeFrame`, `_SetFixedAngle`, `_SetSpinAngularVelocity`, `_SetIntersectionScaleXY`, `_SetDelay*` ... | `shot.Delay`, `shot.Graphic`, `FadeDelete()`, `ToItem()`, `SetDeleteFrameEffect`, `SetSpellFactor`, `SetGrazeDelay`, `SetFixedAngle`, `SetSpin`, `SetHitScale`, `SetDelayGraphic`, `SetDelayScale`, `SetDelayMode` ... | `shot.delay`, `shot.graphic`, `shot:fadeDelete()`, `shot:toItem()`, `shot.deleteEffect`, `shot.spellFactor`, `shot.grazeFrame`, `shot.fixedAngle`, `shot.spin`, `shot:setHitScale(x, y)`, `shot.delayGraphic`, `shot:setDelayScale(...)`, `shot:setDelayMode(...)` ... (see `@std/shot`) |
| Laser extras | `ObjLaser_SetItemDistance`, `ObjStLaser_SetEnd`, `_SetEndGraphic`, `_SetDelayScale`, `_SetPermitExpand`, `_GetPermitExpand`, `_GetAngle` | `laser.SetItemDistance`, `SetLaserEnd`, `SetLaserDelayScale`, `LaserExpand`, `LaserAngle` | `laser.itemDistance`, `laser:setLaserEnd(enabled, graphic)`, `laser:setLaserDelayScale(source, end)`, `laser.laserExpand`, `laser.laserAngle` |
| Shot settings and sheets | `SetShotDeleteEventEnable`, `SetShotTextureFilter`, `SetItemTextureFilter`, `GetShotDataInfoA1` | `Shot.SetDeleteEvent(ShotDeleteEffect.Fade, false)`, `Shot.SetTextureFilter(min, mag)`, `Item.SetTextureFilter(min, mag)`, `Shot.DataInfo(graphic, player)` | `Shot.setDeleteEvent(Enums.ShotDeleteEffect.Fade, false)`, `Shot.setTextureFilter(min, mag)`, `Item.setTextureFilter(min, mag)`, `Shot.dataInfo(graphic, player)` (one table with every field: `sourceRect`, `blend`, `delayColor`, `hitCircles` ..., or nil) |
| Enemy queries | `ObjEnemy_GetInfo` (`INFO_LIFE`, `INFO_DAMAGE_RATE`, `INFO_SHOT_HIT_COUNT`, `INFO_DAMAGE_PREVIOUS_FRAME`), `GetEnemyIntersectionPositionByIdA1/A2`, `GetAllEnemyIntersectionPosition` | `enemy.Life`, `DamageRate`, `ShotHitCount`, `LifeDelta`; `enemy.HitPositions()` / `HitPositions((x, y))`; `Enemy.AllHitPositions((x, y))` | `enemy.life`, `enemy:getDamageRate()`, `enemy.shotHitCount`, `enemy.lifeDelta`; `enemy:hitPositions()` (in the order set) or `enemy:hitPositions(x, y)` (nearest first); `Enemy.allHitPositions(x, y)` |
| Texture size, frame timing | `GetTextureWidth`, `GetTextureHeight`, `GetLastFrameUpdateSpeed`, `GetLastFrameRenderSpeed` | `Texture.Size(path)`, `GameSystem.LastUpdateMs`, `LastRenderMs` | `Texture.size(path)` (width, height), `System.lastUpdateMs()`, `System.lastRenderMs()` (milliseconds with fractions) |
| Float checks | `Float_IsNan`, `Float_IsInf`, `Float_GetSign`, `Float_CopySign`, `Float_Classify` | .NET: `double.IsNaN`, `double.IsInfinity`, `Math.Sign`, `Math.CopySign` | `Mathx.isNan`, `isInf`, `signOf`, `copySign(magnitude, sign)`, `classify` (a `Mathx.FloatType`) |
| Pattern shots | `ObjPatternShot_*` | `PatternShot.Create()` and its members | `PatternShot.create()` and its methods and properties (`@std/patternshot`) |
| Movement | `ObjMove_SetPosition`, `_SetSpeed`, `_SetAngle`, `_SetDestAtFrame`, `_AddPatternA1..A5` | `obj.X`, `obj.Y`, `obj.Speed`, `obj.DirectionAngle`, `obj.MoveTo(x, y, frames, lerp)`; for shots `_AddPatternA1..A5` is `motion.After(frames, Motion.Linear(...))` / `Motion.Change(...)` | `obj.x`, `obj.y`, `obj.speed`, `obj.directionAngle`, `obj:moveTo(x, y, frames, lerp)`; for shots `_AddPatternA1..A5` is `motion:after(frames, Motion.linear{...})` / `Motion.change{...}` (aimed: `aim = true`; a later graphic change: set `shot.graphic` from a task) |
| Movement setters | `ObjMove_SetAcceleration`, `_SetMaxSpeed`, `_SetAngularVelocity`, `_SetAngularAcceleration`, `_SetAngularMaxVelocity`, `_SetSpeedX/Y/XY`, `_GetSpeedX/Y` | `SetAcceleration`, `SetMaxSpeed`, `SetAngularVelocity`, `SetAngularAcceleration`, `SetAngularMaxVelocity`, `SpeedX`, `SpeedY`, `SetSpeedXY(x, y)` | `obj.acceleration`, `obj.maxSpeed`, `obj.angularVelocity`, `obj.angularAcceleration`, `obj.angularMaxVelocity`, `obj.speedX`, `obj.speedY`, `obj:setSpeedXY(x, y)` (angles in degrees) |
| Movement patterns | `ObjMove_AddPatternB1..B3` (velocity along the axes), `C1..C4` (turned by an angle), `D1..D3` (to a point) | Gone. A queue of changes is a motion: `obj.Move(Motion.Linear(...).After(frames, Motion.Change(...)))`; going to a point later is a wait, then `MoveTo`, `MoveToAtSpeed` or `MoveToWeighted` | Gone. A queue of changes is a motion: `obj:move(Motion.linear{...}:after(frames, Motion.change{...}))` (B1's velocity as its speed and angle); going to a point later is `task.wait(frames)` then `obj:moveTo(x, y, frames, lerp)`, `moveToAtSpeed` or `moveToWeighted`; a turning axis velocity is `spin` on a `Motion.accel` |
| Movement control | `ObjMove_SetDestAtSpeed`, `_SetDestAtWeight`, `_SetProcessMovement`, `_GetProcessMovement`, `_GetMoveFrame`, `_GetMovementType`, `_CancelMovement` | `obj.MoveToAtSpeed(x, y, speed)`, `MoveToWeighted(x, y, weight, maxSpeed)`, `ProcessMovement`; to stop: `obj.Move(Motion.Linear(0))` | `obj:moveToAtSpeed(x, y, speed)`, `obj:moveToWeighted(x, y, weight, maxSpeed)`, `obj.processMovement`; no move frame or movement type (keep your own counter; `obj:move` and `obj:moveTo` return how long they take); to stop: `obj:move(Motion.linear{ speed = 0 })` |
| Enemies | `ObjEnemy_Create`, `_SetLife`, `_AddIntersectionCircleA1` and `_SetIntersectionCircleToShot` (→ an attached collider), `_SetDamageRate`, `_SetMaximumDamage`, `_AddLifeEx`, `_SetDeleteFrame`, `GetAllEnemyID` | `Enemy.Create(isBoss)`, `enemy.Life`, `enemy.Collider(...)`, `SetDamageRate`, `SetMaximumDamage`, `AddLifeLimited`, `SetDeleteFrame`, `Enemy.All` | `Enemy.create(isBoss)`, `enemy.life`, `enemy:collider{...}`, `setDamageRate`, `enemy.maximumDamage`, `enemy:addLifeEx`, `enemy.deleteFrame`, `Enemy.all()` |
| Player scripts | `CreatePlayerShotA1`, `ObjPlayer_*`, `ObjSpell_*`, `SetPlayerSpeed`, `SetPlayerClip` | `Shot.CreatePlayerShot`, `Player.Create()` and its members, `SpellArea.Create()`, `player.WalkSpeed`, `player.MovementArea` (and `BurstFire`, [players from parts](csharp/the-stage.md#players-from-parts)) | `Shot.createPlayerShot`, `Player.create()` and its methods, `SpellArea.create()`, `player:setSpeed`, `player:setClip` |
| Player state | `SetForbidPlayerShot`, `IsPermitPlayerShot`, `IsPlayerSpellActive`, `SetPlayerItemScope`, `SetPlayerInvincibleGraze`, `SetPlayerRebirthPosition`, `KillPlayer`, `GetPlayerSpeed`, `GetPlayerClip` ... | `SetShotForbidden`, `CanShoot`, `IsBombActive`, `SetItemPickupRadius`, `SetGrazeWhileInvincible`, `SetRebirthPosition`, `Kill()`, `WalkSpeed`, `MovementArea` ... | `player.forbidShot`, `player.canShoot`, `player.isSpellActive`, `player.itemScope`, `player.grazeWhileInvincible`, `player:setRebirthPosition`, `player:kill()`, `player:getSpeed()`, `player:getClip()` ... |
| Window, clock, frame rate | `GetScreenWidth`, `GetWindowedWidth`, `IsFullscreenMode`, `IsWindowFocused`, `GetCurrentUpdateFps`, `GetSystemTimeMilliS`, `GetCurrentDateTimeS`, `GetStageTimeF` | `GameSystem.RenderSize`, `WindowSize`, `IsFullscreen`, `IsWindowFocused`, `UpdateFps`, `TimeMilliseconds`, `DateTime.Now`, `Stage.CurrentFrame` | `System.renderSize()`, `windowSize()`, `isFullscreen()`, `isWindowFocused()`, `updateFps()`, `timeMilliseconds()`, `dateTime()` (`@std/system`), `Stage.currentFrame()` |
| Sprites and text | `ObjSprite2D_*`, `ObjPrim_*`, `ObjText_*`, `ObjMesh_*`, `ObjSpriteList2D_*` | `new Sprite2D { ... }` and its properties (`SourceRect`, `DestRect`, `Position`, `Alpha`, `BlendMode`, `DrawLayer`), `Primitive2D`/`3D`, `Text`, `Mesh`, `SpriteList2D`, `Sprite3D`, `ParticleList2D`/`3D`, `Trajectory3D` | `Objects.Sprite2D.new{...}` and properties (`sourceRect`, `destRect`, `position`, `alpha`, `blendMode`, `drawLayer`), `Objects.Primitive2D/3D`, `Text`, `Mesh`, `SpriteList2D`, `Sprite3D`, `ParticleList2D/3D`, `Trajectory3D` |
| Render object extras | `ObjRender_SetTextureFilterMin/Mag/Mip/SetTextureFilter`, `Obj_GetType`, `Obj_GetExistFrame`, `ObjPrim_GetVertexPosition/Color/Alpha`, `ObjPrim_SetVertexColorHSV`, `ObjSpriteList2D_SetAutoClearVertexCount`, `ObjText_SetTransCenter`, `ObjText_SetAutoTransCenter`, `ObjText_SetFontWeight`, `ObjText_GetTextLength`, `ObjText_GetTextLengthCU/CUL` | `obj.SetTextureFilter(min, mag, mip)`, the object's C# type (`obj is Shot`), `ExistFrame`, `prim.GetVertex(i)`, -, `list.AutoClearVertices`, `text.TransCenter`, `AutoTransCenter`, `FontBold`, `text.LineCount`, `GetLineLength(line)`, `TotalWidth` | `obj:setTextureFilter(min, mag, mip)` / `obj.filterMin` ... (`Enums.TextureFilter`), `obj.objectType` (`Enums.ObjectType`), `obj.existFrame` (also on stage objects), `prim:getVertex(i)` / `getVertexPosition` / `getVertexColor` / `getVertexAlpha`, `prim:setVertexColorHsv`, `list.autoClearVertexCount`, `text.transCenter`, `text.autoTransCenter`, `text.fontWeight` (700 and up is bold: the engine's fonts have two faces), `text:getLength()`, `text:getLengthCU()`, `text:getLengthCUL()` |
| Render priority | `Obj_SetRenderPriority`, `Obj_SetRenderPriorityI`, `ObjRender_SetPermitCamera`, `SetShotRenderPriorityI`, `SetItemRenderPriorityI` | a named draw layer: `obj.DrawLayer = "effects"`, your own with `Layers.Define(name, above: ..., camera: ...)`; `Stage.SetShotDrawLayers`; within a layer, `obj.DrawOrder`, `BringToFront()`, `SendToBack()`, `BringInFrontOf(other)`, `SendBehind(other)` | a named draw layer: `obj.drawLayer = "effects"`, your own with `Layers.define(name, { above = ..., camera = ... })`; `Stage.setShotDrawLayers`; within a layer, `obj.drawOrder`, `obj:bringToFront()`, `sendToBack()`, `bringInFrontOf(other)`, `sendBehind(other)` |
| Camera, fog | `SetCameraFocusX` ..., `SetFogParam` | `Camera.Set(...)`, `Fog.Set(...)` | `Camera.set(...)`, `Fog.set(...)` from `@std/camera` |
| Render to texture | `RenderToTextureA1`, `GetReservedRenderTargetName`, `SetInvalidRenderPriorityA1` | `RenderTexture.Render(target, range)`, `RenderTexture.Reserved(i)`, `RenderTexture.SetVisible(range, false)` / `ShowAll()` | `RenderTexture.render(target, range)`, `RenderTexture.reserved`, `RenderTexture.setVisible(range, false)` / `showAll()` |
| Render targets, saving pictures | `CreateRenderTarget`, `CreateRenderTargetEx`, `ClearRenderTargetA1`-`A3`, `SaveSnapShotA1`-`A3`, `SaveRenderedTextureA1`-`A3` | `RenderTexture.Create(name, width, height)`, `RenderTexture.Clear(...)`, `GameSystem.SaveSnapshot(path, rect, format)`, `Texture.Save(name, path, rect, format)`, `Texture.Encode(name, rect, format)` | `RenderTexture.create(name, width, height)` (freed by `Texture.unload`), `RenderTexture.clear(name, argb, rect)`, `System.saveSnapshot(path, rect, format)`, `Texture.save(name, path, rect, format)`, `Texture.encode(name, rect, format)` for the bytes. Rectangles are `{left, top, right, bottom}`; the format follows the extension (PNG, BMP or JPEG; `Enums.ImageFormat`). Files follow the `fs` rules: with the default `fileAccess` (sandbox) nothing can be written, and nothing is written while a replay plays. A render target holds what was drawn into it by the end of the last frame |
| Transition | `RenderSceneToTransitionTexture`, `GetTransitionRenderTargetName` | `Transition.FadeOut()` / `Transition.Capture()` and `Transition.Texture` | `Transition.fade()` / `Transition.capture()` and `Transition.TEXTURE` |
| Sound | `LoadSound`, `PlaySE`, `PlayBGM`, `StopSound`, `SetSoundDivisionVolumeRate` | `Sound.Preload`, `Sound.PlaySe`, `Sound.PlayBgm`, `Sound.Stop`, `Sound.SetDivisionVolume` | `Sound.preload`, `Sound.playSe`, `Sound.playBgm`, `Sound.stop`, `Sound.setDivisionVolume` |
| Sound objects | `ObjSound_Create`, `_Load`, `_Play`, `_Stop`, `_SetVolumeRate`, `_SetPanRate`, `_SetLoopTime`, `_Seek`, `_GetInfo` ... | `Sound.Create(path, division)` and its members (`Play`, `Stop`, `Volume`, `Pan`, `Loop`, `SetLoopTime`, `Seek`, `LengthSeconds` ...) | `Sound.create(path, division)` and its methods and properties (`play`, `stop`, `volume`, `pan`, `loop`, `setLoopTime`, `seek`, `length`, ...). In both, volume and pan are fractions (0 to 1, -1 to 1), not the old percentages. Not available: `ObjSound_GetSamplesFFT`, `SetResumeEnable` |
| Items | `CreateItemA1`, `CreateItemU1`, `CreateItemU2`, `CreateItemScore`, `LoadItemData`, `ObjItem_SetMoveToPlayer`, `ObjItem_SetRenderScoreEnable` | `Item.CreateA1`, `Item.CreateCustomA1`, `Item.CreateCustomA2`, `Item.CreateScore`, `Item.LoadItemData`, `item.MoveToPlayer`, `item.SetRenderScore` (`ITEM_*` are `ItemType`) | `Item.create`, `Item.createUser`, `Item.createScoreText`, `Item.loadData`, `item:moveToPlayer()`, `item.renderScore` (`@std/item`; `ITEM_*` are `Enums.ItemType`) |
| Item objects | `ObjItem_SetItemID`, `_SetDefinedMovePatternA1`, `_GetInfo`, `_SetAutoCollectEnableFlags`, `_SetIntersectionRadius`, `_SetIntersectionEnable`, `_GetIntersectionEnable`, `_SetMoveToPlayer`, `_IsMoveToPlayer`, `_Collect`, `_SetAutoDelete`, `_SetDefaultCollectMovement`, `_SetPositionRounding` | `item.ImageId`, `MoveType`, `SetAutoCollect`, `SetHitRadius`, `IntersectionEnable`, `MovingToPlayer`, `Collect()`, `SetAutoDelete`, `SetDefaultCollectMovement`, `SetPositionRounding` | `item.imageId`, `item.moveType` (`Enums.ItemMoveType`), `item.autoCollect` (`Enums.ItemAutoCollect` added up), `item.hitRadius`, `item.intersectionEnable`, `item.movingToPlayer` (fires `Events.itemCollect` / `Events.itemCancel` like the original), `item:collect()`, `item.autoDelete`, `item.defaultCollectMovement`, `item.positionRounding` |
| Textures | `LoadTexture`, `LoadTextureInLoadThread`, `RemoveTexture` | `Texture.Preload`, `Texture.PreloadAsync` (an `AssetLoad` to wait for), `Texture.Unload` ([Textures](csharp/the-stage.md#textures)) | `Texture.load`, `Texture.loadAsync` (wait for it with `Flow.await`), `Texture.unload` |
| Input | `GetVirtualKeyState(VK_OK)` | an action: `Actions.Ok.IsPressed`, `Actions.Shot.IsDown`, `Actions.Bomb.State`; `Input.VirtualKeyState(...)` for a virtual key of your own | an action: `Actions.pressed("ok")`, `Actions.down("shot")`, `Actions.state("bomb")` (`@std/actions`); `Input.virtualKeyState(...)` for a virtual key of your own (an `Enums.KeyState`) |
| Keyboard and mouse | `GetKeyState(KEY_*)`, `GetMouseState`, `GetMouseX`, `GetMouseY`, `GetMouseMoveZ`, `SetVirtualKeyState`, `GetVirtualKeyMapping`, `AddVirtualKey`, `AddReplayTargetVirtualKey`, `SetSkipModeKey` | `Input.KeyState(Key.X)`, `MouseState(MouseButton.Left)`, `MousePosition`, `MouseWheel`, `SetVirtualKeyState`, `GetBinding`, `Bind`, `AddReplayTarget`, `SetSkipKey` | `Input.keyState(Enums.Key.X)`, `mouseState(Enums.MouseButton.Left)`, `mouseX()` / `mouseY()` / `mousePosition()`, `mouseWheel()`, `setVirtualKeyState`, `virtualKeyMapping`, `addVirtualKey`, `addReplayTarget`, `setSkipKey` (`@std/input`). In both, keys are USB HID scancodes (the key by its place, not by the layout), not the DirectInput `KEY_*` numbers; the mouse is in the picture's own coordinates (640x480 by default). Raw keys and the mouse are not recorded in replays; a replay target records a virtual key you made up (up to 7, in the order added) |
| Window | `GetMonitorWidth`, `GetMonitorHeight`, `SetWindowTitle`, `GetConfigWindowTitle`, `SetEnableUnfocusedProcessing` | `GameSystem.MonitorSize`, `GameSystem.SetWindowTitle(title)`, -, `GameSystem.SetUnfocusedProcessing(true)` | `System.monitorSize()`, `System.setWindowTitle(title)`, `System.configWindowTitle()`, `System.setUnfocusedProcessing(true)` (`@std/system`) |
| Replays | `SetStageReplayFile`, `SaveReplay`, `LoadReplayList` | `StageReplay`, `ReplayFile`, `ReplayStore` (`Save`, `Load`, `LoadAll`), `ReplayScenes.Save/Select` | `Replay.newStage()`, `Replay.newFile()`, `file:save(...)`, `Replay.list(...)`, `ReplayScenes.save/select` |
| Common data | `SetCommonData`, `GetCommonData`, `CreateCommonDataArea`, `SetAreaCommonData`, `GetAreaCommonData`, `DeleteCommonData`, `ClearCommonData`, `GetCommonDataValueKeyList`, `GetCommonDataAreaKeyList`, `IsCommonDataAreaExists`, `CopyCommonDataArea`, `DeleteWholeAreaCommonData`, `LoadCommonDataValuePointer`, `GetCommonDataPtr`, `SetCommonDataPtr`, `SaveCommonDataAreaA1/A2`, `LoadCommonDataAreaA1/A2`, `SaveCommonDataAreaToReplayFile`, `LoadCommonDataAreaFromReplayFile`, `SetReplayUserData`, `GetReplayUserData`, `IsReplayUserDataExists` | `CommonData.Areas[area]` and its `Set`, `Get`, `Contains`, `Remove`, `Keys`, `Clear`, `Save`, `Load`, `SaveToReplay`, `LoadFromReplay`; `CommonData.SetDefault` ... for the default area; `ReplayFile.SetUserData/GetUserData/HasUserData` (the full table is in [Common data](csharp/the-stage.md#common-data)) | `CommonData.set/get/has/delete/clear/keys` (the default area), `CommonData.area(name)` and its `set/get/has/delete/clear/keys/ref`, `CommonData.exists/areaNames/copyArea/deleteArea`, `ref:get/set/isValid`, `area:save(path)` / `area:load(path)`, `area:saveToReplay()` / `area:loadFromReplay()`, `file:setUserData/getUserData/hasUserData` (`@std/commondata`, `@std/replayfiles`). Values are numbers, booleans, strings and lists of those, stored as copies. Without a path, `save`/`load` use `data/<CommonData.saveName>_common_<area>.dat` (set `saveName` once; the original used the script's name). `set` on an area that does not exist makes it (the original ignored the call). The data lives for one run, from the first script to the last, and files follow the `fileAccess` rules |
| Paths | `GetCurrentScriptDirectory`, `GetFileDirectory`, `GetFileName`, `GetFileNameWithoutExtension`, `GetFileExtension`, `GetFilePathList`, `GetDirectoryList`, `IsFileExists`, `IsDirectoryExists` | `ScriptDirectory` (or `Scheduler.DirectoryOf(assembly)`); the rest is .NET's `System.IO.Path`, `File` and `Directory` | `script.directory()`, `Path.directory`, `Path.name`, `Path.stem`, `Path.extension`, `Path.listFiles`, `Path.listDirectories`, `Path.isFile`, `Path.isDirectory` (`@std/path`). Also `Path.join`, `Path.normalize`, `Path.relative`, `Path.withExtension`, `Path.isAbsolute`, and `Path.fromScript(p)` for a path relative to the running script. Directories end in `/` (`Path.directory("a/b.txt")` is `"a/"`), extensions keep their dot (`".txt"`). The listings and existence checks go through `fs` and follow its file access rules. Not available: `GetParentScriptDirectory`, `GetWorkingDirectory`, `GetModuleDirectory`, `GetModuleName`, `GetFileDirectoryFromModule`, `GetFileTopDirectory` (paths are relative to the game folder, which is `""`) |
| Files | `ObjFile_*` | .NET's `System.IO` (not sandboxed) | `io.open`, `fs.*` ([file access](luau/guide.md#files)) |
| Default effects | `TExplosionA` ... | `DefaultEffects.ExplosionA` | `Effects.explosionA` |
| Angles, distances, rotation | `NormalizeAngle`, `AngularDistance`, `ReflectAngle`, `distance`, `dottheta`, `Rotate2D`, `Rotate3D`, `sincos`, `cbrt`, `nroot`, `erf`, `gamma` | `MathDeg` (`SinCos` ...), `Math.Cbrt`, .NET's `System.Numerics` (`Vector2.Distance`, `Matrix3x2.CreateRotation` ...); no helpers of the engine's own | `Mathx.normalizeAngle`, `angularDistance`, `reflectAngle`, `distance`, `angleBetween`, `rotate2D`, `rotate3D`, `sincos`, ... (`@std/mathx`; the `R` variants are `...Rad`) |
| Easing and interpolation | `Interpolate_Linear`, `_Smooth`, `_X`, `_Hermite`, `_X_Angle`, `_X_Array` ... | `LerpType` for `MoveTo`; otherwise .NET (`double.Lerp`, `Vector2.Lerp`) | `Mathx.interpolate(a, b, x, lerpType)`, `interpolateHermite`, `interpolateAngle`, `interpolateArray` ...; vectors are Lua lists |
| Effect randomness | `prand`, `prand_int`, `psrand`, `count_rand` | `System.Random` for effects only (never for gameplay) | `Mathx.prand`, `prandInt`, `prandSeed`; `Stage.randCount()` counts `Stage.rand` calls |
| Colour | `ColorARGBToHex`, `ColorHexToARGB`, `ColorRGBtoHSV`, `ColorHSVtoRGB` ... | `Rgb`, `Rgba`; no HSV helpers | `Color.argbToHex`, `hexToArgb`, `rgbToHsv`, `hsvToRgb`, `hsvToHex` (`@std/color`) |
| Matrices | `MatrixIdentity`, `MatrixMultiply`, `MatrixLookatLH`, `MatrixTransformVector` ... | .NET's `System.Numerics.Matrix4x4` (`Camera.ViewMatrix` ... return one) | `Matrix.identity`, `multiply`, `lookAtLH`, `transformVector` ... (`@std/matrix`, Direct3D layout as a list of 16) |
| Shape tests | `IsIntersected_Line_Circle`, `IsIntersected_Polygon_Polygon` ..., `GetObjectDistance`, `GetAngleToPlayer` | -; for objects, `a.Intersects(b)`; aiming is `aim: true` in a `Motion` | `Geometry.lineCircle`, `polygonPolygon` ..., `objectDistance`, `angleToPlayer` (`@std/geometry`, same arguments) |

## Constants

`DS_*` shot graphics are `DS.*` in both languages (same names without the prefix; `@std/ds` in Luau). The other old constants are
enums: in C#, `BlendMode`, `PrimitiveType`, `LerpType`, `VirtualKey`, `Key`, `KeyState`, `PlayerState`, `ItemType` ...
(`BlendMode.AddRgb`, `VirtualKey.Ok`, `KeyState.Push`); in Luau, `BLEND_*`, `PRIMITIVE_*`, `LERP_*`, `VK_*`, `KEY_*`, `STATE_*`, `OBJ_*`
and `EV_*` are in `@std/enums` (`Enums.BlendMode.AddRgb`, `Enums.VirtualKey.Ok`, `Enums.KeyState.Push`, `Enums.StageEvent.Graze`, ...).

## Not available, and what to do instead

| Old feature | What to do |
| --- | --- |
| Shot instance functions `ObjShot_*` beyond hit circles, damage, penetration, spell resist, erase, auto delete | Pick the shot call that sets what you need; `PatternShot` for patterns with transforms |
| `ObjItem_Create`, `ObjItem_Regist`, `CreateItemA2`, `StartItemScript` | Make items with the item calls (they are registered at once); the item events arrive as signals (`ItemGet` / `itemGet`, ...) |
| Shader objects (`ObjShader_*`, HLSL) | The renderer is OpenGL, so the shader itself has to be rewritten, in the engine's Godot-style shader language or in GLSL; then shaders and materials take the place of the old calls. See [Shaders](shaders.md), which has a table of the old functions. Not available: `ObjShader_SetTechnique` (GLSL has no techniques); `SetShaderI` / `ResetShaderI` are done [another way](shaders.md#a-whole-range-of-layers) |
| `SetWindowedDisplayMatrix`, `SetFullscreenDisplayMatrix`, `SetWindowedDisplayShader`, `SetFullscreenDisplayShader`, `GetConfigWindowSizeIndex` / `GetConfigWindowSizeList` | Not available: the picture is scaled to the window by the engine (`window.scaling` in [`th_dnh.def`](engine.md#the-game-folder-th_dnhdef)) |
| `ObjText_SetFontType` | C#: `text.FontFamily = "Arial"` (or `TrySetFontFamily`), among the fonts installed on the machine ([Fonts](csharp/the-stage.md#fonts)). Luau: not available; text uses the engine's font chain |
| `ObjText_SetFontCharacterSet`, `ObjRender_SetLighting*` (per-object lights), `ObjRender_SetFogEnable` per object, `ObjPrim_SetVertexIndex` | Not available; light and fog are for the whole scene |
| `@Finalize`, `@Loading`, `@BackGround` | C#: `using` and `finally` blocks in a task (they run however the task ends, [Cleaning up](csharp/scripts-and-tasks.md#cleaning-up-objects)), loading in `Initialize` (`Texture.PreloadAsync`), a background task added in `Initialize`. Luau: clean up at the end of `mainLoop`; do loading in `initialize`; start a background task in `initialize` |
| `NotifyEvent` between scripts, `Obj_SetValue` | C#: fields and methods of your classes, and signals; Luau: call methods and use fields of the tables |
| `.mqo` meshes | Convert to glTF, fbx or obj |

## Pitfalls

- **Indexing.** Lua tables start at 1 and a `for` range includes both ends; `ascent(i in 0..n)` is `for i = 0, n - 1`. C# arrays start
  at 0 as the old ones did.
- **Frames.** A task started with `AddTask` / `task.spawn` runs at once, up to its first wait, as a task call did in the original,
  from a task, an event listener or `Initialize` alike; then the caller carries on, in the same frame. A task started by the main loop
  makes one step in that frame, where the original stepped it again when `@MainLoop` yielded. Its later frames come in creation order,
  where the original walked the tasks backwards, so two tasks that touch the same thing in one frame can do so in the other order. A
  started script or scene first runs on the next frame, as `StartScript` did. `Wait.Frame` / `task.wait(1)` is `yield;`.
- **Randomness.** Use `Stage.Rand` / `Stage.rand` for anything that changes the game, or a replay of your stage will not play back the
  same (`math.random` is removed from Luau on purpose; `System.Random` in C# is not recorded).
- **Sprite rectangles.** They are optional: a sprite that was given only a texture shows all of it at its own size, to the right and down
  from its position (`SetDestCenter()` / `setDestCenter()` centres it). Without a `DestRect` / `destRect` it is as large as its source.
  Particle lists still need both.
- **Degrees.** `Math.Sin` and `math.sin` take radians; `MathDeg.Sin` and `Deg.sin` take degrees like the old `sin`.
- **Damage rates are 0 to 1, not 0 to 100.** `ObjEnemy_SetDamageRate(obj, 100, 100)` was full damage in ph3 and older ph3sx; here
  full damage is `1`, the default. Divide the old rates by 100: `ObjEnemy_SetDamageRate(obj, 10, 10)` becomes
  `boss.SetDamageRate(0.1, 0.1)` / `boss:setDamageRate(0.1, 0.1)`. A rate left as `100` makes the enemy take 100 times the damage.
  The rates read back (`DamageRate` / `getDamageRate()`) are on the same scale. Scripts written for a later ph3sx already use it. The
  damage of the shots and bombs themselves has not changed.
- **Hit circles.** `ObjEnemy_AddIntersectionCircleA1` and the per-frame `ObjEnemy_SetIntersectionCircleToShot` / `ToPlayer` are
  gone: attach the shapes once with `enemy.Collider(hurtbox: ..., body: ..., both: ...)` / `enemy:collider{ hurtbox = ..., body = ...,
  both = ... }` and attach again to change them ([Hit areas](engine.md#hit-areas)).
- **Handles.** A shot or enemy can be deleted by the engine at any time; test `IsDeleted` / `isDeleted` before using one you kept, or
  make the task belong to the object (`AddTask(..., owner: obj)`, `obj:spawn(...)`). Sprites and text can own tasks too.
- **Loops that never yield.** In Luau they are stopped by the instruction budget with an error; in C# they freeze the game. Every
  loop in a task needs a wait.
