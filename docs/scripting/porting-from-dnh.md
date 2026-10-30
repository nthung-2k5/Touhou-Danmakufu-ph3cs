# Porting scripts from Danmakufu (.dnh)

The old script language and its VM are gone. A script written in it does not run here and there is no converter; you rewrite
it as a C# class against the API in this repository. This page is the guide for doing that.

The new API is a **partial** port of the old function list. It covers what the bundled ph3sx samples, the ExRumia package
and the default player use, which is most of what ordinary boss, stage and player scripts need. Some families are missing
or smaller; [Not available](#not-available-and-what-to-do-instead) lists every gap I know of with a workaround. Read that
list before you start, so you know early whether a script is a good candidate.

Throughout, **✔** means the same behaviour, **≈** means close but different (read the note), **✘** means not available.

Contents: [mental model](#the-mental-model) - [workflow](#workflow) - [worked example](#worked-example-sample-a02) -
[language](#language) - [script structure](#script-structure-and-events) - [functions by family](#functions-by-family) -
[constants](#constants) - [drawing order](#drawing-order) - [not available](#not-available-and-what-to-do-instead) -
[pitfalls](#pitfalls) - [mechanical substitutions](#mechanical-substitutions)

## The mental model

| Old language | New API |
| --- | --- |
| A script is a text file with a header (`#TouhouDanmakufu[Single]`, `#Title[...]`) | A class with `[Script(ScriptType.Single, Title = "...")]`, compiled into a DLL |
| `#include "..."` | `using`, ordinary C# classes; `DS_*` shot constants are `DS.*` |
| `@Initialize`, `@MainLoop`, `@Event`, `@Finalize` | `Initialize()`, `MainLoop()`, virtual `On...` methods and virtual properties, `try`/`finally` |
| `@MainLoop` is run again every frame | `MainLoop()` is a coroutine that runs once; you write the `while (true)` and the `yield return null;` |
| Objects are numbers (IDs) | Objects are C# objects; the "ID" is the reference |
| `ObjXxx_DoThing(obj, ...)` | `obj.DoThing(...)`, or a property |
| `task`, `yield;`, `wait(n)` | `IEnumerable<object?>` methods, `yield return null;`, `yield return Frames(n);` |
| Every number is a double | Real types; `int / int` is an integer division |
| `CreateShotA1(...)` returns an ID that can be ignored | `Shot.CreateA1(...)` returns a `Shot?` (null when the shot cap is hit) |
| Single script creates its own boss `ObjEnemy` | The boss scene creates it: `Boss` exists in `Initialize` |

## Workflow

1. **Triage.** Read the script once and check each function against [Not available](#not-available-and-what-to-do-instead).
   Shader scripts, scripts built on `ObjShot_*` / `ObjLaser_*` instance functions, and scripts that read raw keys or the
   mouse need more than a translation. Everything else is usually mechanical.
2. **Pick the base class.** `#TouhouDanmakufu[Single]` becomes a `BossStep`; `Plural` and `Stage` become a `DanmakufuScript`
   (a `Plural` builds a `BossScene` of steps); `Package` is a `DanmakufuScript` with `Stage = false`; `Player` is a
   `PlayerScript`. See [Concepts](concepts.md#kinds-of-script).
3. **Create the project** with `dotnet new danmakufu-script` ([Getting started](getting-started.md)) and put the assets next to the
   DLL.
4. **Translate the structure**: header to attribute, `@Event` answers to virtual properties, `@Initialize` to `Initialize`,
   `@MainLoop` to `MainLoop` with its loop and yield made explicit. Each `task` becomes a routine started with `AddTask`.
5. **Translate the calls** with the tables below. Keep the old variable and task names while you do; rename afterwards.
6. **Build, run, compare.** With hot reload on, edit, rebuild and the stage restarts. Compare the first minute against the
   original: shot counts, angles, timing and drawing order are the usual differences. `DNH_INVINCIBLE=1` and
   `DNH_BOSS_LIFE=0.02` make that comparison quicker ([debugging aids](getting-started.md#debugging-aids)).
7. **Fix the leftovers.** Anything marked ✘ you worked around gets a comment saying what the original did.

## Worked example: Sample A02

The original `SampleA02.txt` (a boss that fires five shots aimed at the player every second), with the English comments of
the ph3sx distribution:

```
#TouhouDanmakufu[Single]
#ScriptVersion[3]
#Title["SampleA02"]
#Text["SampleA02: 5-way aimed at the player"]

#include "script/default_system/Default_ShotConst.txt"

let objEnemy;
let frame = 0;

@Event
{
    alternative(GetEventType())
    case(EV_REQUEST_LIFE)
    {
        SetScriptResult(500);
    }
}

@Initialize
{
    objEnemy = ObjEnemy_Create(OBJ_ENEMY_BOSS);
    ObjEnemy_Regist(objEnemy);

    let imgExRumia = GetCurrentScriptDirectory ~ "ExRumia.png";
    ObjPrim_SetTexture(objEnemy, imgExRumia);
    ObjSprite2D_SetSourceRect(objEnemy, 64, 1, 127, 64);
    ObjSprite2D_SetDestCenter(objEnemy);

    let cx = GetStgFrameWidth() / 2;
    ObjMove_SetDestAtFrame(objEnemy, cx, 60, 60);
}

@MainLoop
{
    let ex = ObjMove_GetX(objEnemy);
    let ey = ObjMove_GetY(objEnemy);

    if (frame == 60)
    {
        let px = GetPlayerX();
        let py = GetPlayerY();
        let angleToPlayer = atan2(py - ey, px - ex);

        let angle = -30;
        while (angle <= 30)
        {
            CreateShotA1(ex, ey, 3, angle + angleToPlayer, DS_RICE_S_BLUE, 30);
            angle += 15;
        }
        frame = 0;
    }

    ObjEnemy_SetIntersectionCircleToShot(objEnemy, ex, ey, 32);
    ObjEnemy_SetIntersectionCircleToPlayer(objEnemy, ex, ey, 24);

    frame++;

    if (ObjEnemy_GetInfo(objEnemy, INFO_LIFE) <= 0)
    {
        Obj_Delete(objEnemy);
        CloseScript(GetOwnScriptID());
        return;
    }
}
```

The port, line by line the same script:

```csharp
using Danmakufu.Host;

namespace Samples;

[Script(ScriptType.Single, Title = "SampleA02", Text = "SampleA02: 5-way aimed at the player")]  // header
public sealed class SampleA02 : BossStep
{
    private int _frame;                                       // let frame = 0;   (script-level let: a field)

    public override double Life => 500;                       // @Event / EV_REQUEST_LIFE / SetScriptResult(500)

    public override void Initialize()                         // @Initialize
    {
        // ObjEnemy_Create / ObjEnemy_Regist: nothing to do, the boss scene made `Boss`
        Boss.SetTexture(ScriptDirectory + "ExRumia.png");     // GetCurrentScriptDirectory ~ "..."
        Boss.SetSourceRect(RectF.FromLTRB(64, 1, 127, 64));   // the old rect is left, top, right, bottom
        Boss.SetDestCenter();
        Boss.MoveTo(Stage.FrameWidth / 2, 60, 60);            // ObjMove_SetDestAtFrame
    }

    public override IEnumerable<object?> MainLoop()           // @MainLoop
    {
        while (true)                                          // the loop @MainLoop had built in
        {
            float ex = Boss.X;                                // ObjMove_GetX
            float ey = Boss.Y;

            if (_frame == 60)
            {
                Player player = Player.Current!;              // GetPlayerX() / GetPlayerY()
                double angleToPlayer = Deg.Atan2(player.Y - ey, player.X - ex);   // atan2 works in degrees

                for (double angle = -30; angle <= 30; angle += 15)
                    Shot.CreateA1(ex, ey, 3, (float)(angle + angleToPlayer), DS.RICE_S_BLUE, 30);
                _frame = 0;
            }

            Boss.SetIntersectionCircleToShot(ex, ey, 32);
            Boss.SetIntersectionCircleToPlayer(ex, ey, 24);

            _frame++;

            if (Boss.Life <= 0)                               // ObjEnemy_GetInfo(.., INFO_LIFE)
            {
                Boss.Delete();                                // Obj_Delete
                CloseScript();                                // CloseScript(GetOwnScriptID())
                yield break;                                  // return
            }

            yield return null;                                // the yield @MainLoop did at the end of every pass
        }
    }
}
```

The shipped port, `managed/Scripts/Samples/SampleA.cs`, moves the parts every sample repeats (flying in, hit circles, the delete
at life 0) into a shared base class `SampleBoss`. That is a good habit for a package of attacks.

## Language

| Old | C# |
| --- | --- |
| `let a = 1;` / `let a;` | `var a = 1;` / a field. Choose a real type (`int`, `float`, `double`, `bool`, `string`) |
| `let` at script level | A field of the class |
| `let` inside `@MainLoop` | A local of `MainLoop`. **It now lives across frames**; in the old language it was re-created every pass |
| `local { ... }` | A plain `{ ... }` block |
| `if / else if / else`, `while`, `break`, `continue` | The same |
| `loop(n) { ... }` | `for (int i = 0; i < n; i++) { ... }` |
| `loop { ... }` | `while (true) { ... }` |
| `ascent(i in a .. b)` | `for (int i = a; i < b; i++)` (the upper bound is exclusive) |
| `descent(i in a .. b)` | `for (int i = b - 1; i >= a; i--)` |
| `alternative(x) case(1) { } case(2, 3) { } others { }` | `switch (x) { case 1: ...; break; case 2: case 3: ...; break; default: ...; break; }` (no fall-through in either) |
| `function f(a, b) { return a + b; }` | A method with typed parameters and a return type |
| `sub s { ... }` | A method |
| `task T(a) { ... }` | An `IEnumerable<object?> T(int a)` iterator method. **Call it with `AddTask(T(a));`**; a bare `T(a);` does nothing |
| `yield;` | `yield return null;` |
| `wait(n);` | `yield return Frames(n);` |
| A function that calls `yield`/`wait` | An iterator returning `IEnumerable<object?>`; the caller writes `yield return F();` |
| `return;` | `yield break;` in a routine, `return;` in a plain method |
| `a ~ b` (concatenate strings or arrays) | `a + b` for strings; `List<T>.Add` / `AddRange` or `Concat` for arrays |
| `a ^ b` (power) | `Math.Pow(a, b)` |
| `[1, 2, 3]`, `a[i]` | `new[] { 1, 2, 3 }` or `List<int>`, `a[i]` |
| `length(a)`, `append(a, x)`, `erase(a, i)` | `a.Length` / `a.Count`, `list.Add(x)`, `list.RemoveAt(i)` |
| `IntToString(i)`, `ToString(x)` | `i.ToString(CultureInfo.InvariantCulture)`. Always pass the invariant culture; the default follows the machine's locale (a decimal comma on some machines) |
| `true`, `false`, `&&`, `\|\|`, `!` | The same |
| `//` and `/* */` comments | The same |
| `#include "x.txt"` | `using`, a base class, a static class or a `partial` class |
| `NotifyEvent`, `NotifyEventAll`, `SetScriptArgument`, `GetScriptArgument` | Call a method or set a field on the other script object. Scripts are objects now |
| `Obj_SetValue(obj, key, v)`, `Obj_GetValue` | A field or dictionary in your own class |

Math:

| Old | C# | |
| --- | --- | --- |
| `sin(x)`, `cos(x)`, `tan(x)`, `asin(x)`, `acos(x)`, `atan2(y, x)` | `Deg.Sin(x)`, `Deg.Cos(x)`, `Deg.Tan(x)`, `Deg.Asin(x)`, `Deg.Acos(x)`, `Deg.Atan2(y, x)` | ✔ degrees, like the old ones |
| `atan(x)` | `Math.Atan(x) * 180 / Math.PI` | ≈ no `Deg.Atan` |
| `rand(a, b)`, `rand_int(a, b)` | `Stage.Rand(a, b)`, `Stage.RandInt(a, b)` | ✔ **required** for replays |
| `pi` | `Math.PI` | ✔ |
| `floor`, `ceil`, `round`, `truncate`, `absolute`, `min`, `max`, `sqrt`, `log`, `log10` | `Math.Floor`, `Math.Ceiling`, `Math.Round`, `Math.Truncate`, `Math.Abs`, `Math.Min`, `Math.Max`, `Math.Sqrt`, `Math.Log`, `Math.Log10` | ✔ (`Math.Round` rounds halves to even; pass `MidpointRounding.AwayFromZero` for the old behaviour) |

## Script structure and events

### Header

| Old | New |
| --- | --- |
| `#TouhouDanmakufu[Single]` ... `[Plural]`, `[Stage]`, `[Package]`, `[Player]` | `ScriptType.Single` ... `Plural`, `Stage`, `Package`, `Player` |
| `#Title`, `#Text`, `#Image`, `#ReplayName`, `#ID` | `Title`, `Text`, `Image`, `ReplayName`, `Id` |
| `#Background`, `#System`, `#Player` | `Background` (only IceMountain is recognised), `System` (metadata), `Players` |
| `#ScriptVersion` | Dropped |

### `@Event` and the boss answers

The `EV_REQUEST_*` answers of a boss script are virtual properties of `BossStep`. The other events are virtual methods of
`StageEventHandler`, which scripts, boss steps and player scripts all derive from.

| Old event | New |
| --- | --- |
| `EV_REQUEST_LIFE` | `Life` (or `Lives` for several bosses) |
| `EV_REQUEST_TIMER` | `TimerSeconds` |
| `EV_REQUEST_IS_SPELL` | `IsSpell` (or call `StartSpell()` later) |
| `EV_REQUEST_SPELL_SCORE` | `SpellScore` |
| `EV_REQUEST_IS_LAST_SPELL` | `IsLastSpell` |
| `EV_REQUEST_IS_DURABLE_SPELL` | `IsDurable` |
| `EV_REQUEST_REQUIRE_ALL_DOWN` | `RequireAllDown` |
| `EV_GRAZE` | `OnGraze(shotHandle, x, y)` |
| `EV_HIT` | `OnPlayerHit(hitObject)` |
| `EV_PLAYER_SHOOTDOWN` | `OnPlayerShootdown()` |
| `EV_PLAYER_REBIRTH` | `OnPlayerRebirth()` |
| `EV_REQUEST_SPELL` | `OnPlayerSpell()` (stock already reduced; call `Player.EndSpell()` when the bomb is over) |
| `EV_DELETE_SHOT_IMMEDIATE`, `_TO_ITEM`, `_FADE` | `OnShotDeleted(effect, shotDataId, x, y)` with `ShotDeleteEffect.Immediate`, `ConvertToItem`, `Fade` |
| `EV_DELETE_SHOT_PLAYER` | `OnPlayerShotDeleted(shotHandle, shotDataId, hitObject, x, y)` |
| `EV_GET_ITEM`, `EV_COLLECT_ITEM`, `EV_CANCEL_ITEM` | `OnItemGet`, `OnItemCollect`, `OnItemCancel` |
| `EV_START_BOSS_SPELL`, `EV_GAIN_SPELL`, `EV_END_BOSS_STEP` | `BossScene.SpellStarted`, `SpellGained`, `StepEnded` (C# events; subscribe in `Initialize`) |
| `EV_START_BOSS_STEP` | No event; use the step's `Initialize()` |
| `GetEventType()`, `GetEventArgument(n)`, `SetScriptResult(v)` | Gone: each event has a typed method, each answer a property |

Events no longer go to a separate item script or player script by id: every event goes to the running stage script, the active
boss step and the player script. Override the method where you want to react.

### `@Finalize`

There is none. Put the body of the routine in `try { ... } finally { cleanup }`: when the script is closed its tasks are disposed
and the `finally` runs.

### Starting and ending scripts

| Old | New |
| --- | --- |
| `GetOwnScriptID()` | Not needed: you are `this` |
| `CloseScript(GetOwnScriptID())` | `CloseScript()` |
| `LoadScript(path)` + `StartScript(id)` | `StartScript(new OtherScript())`; the script must be in the same assembly or a referenced one. Returns a `ChildScript` |
| `CloseScript(id)` | `child.Close()` |
| `IsCloseScript(id)` (wait for a script to end) | `child.IsClosed` |
| `LoadScriptInThread(...)` | Not needed; loading is synchronous |
| `CloseStgScene()` | `CloseStage()` |
| `ClosePackage()` | `CloseScript()` from the package script |

### Boss scenes

| Old | New |
| --- | --- |
| `ObjEnemyBossScene_Create()`, `_Add(scene, group, path)`, `_LoadInThread`, `_Regist` | `var scene = new BossScene(); scene.Add(group, new MyStep()); AddTask(scene.Run());` Steps are objects, not paths |
| `ObjEnemyBossScene_StartSpell` | `StartSpell()` in a step, or `IsSpell => true` |
| `ObjEnemyBossScene_GetInfo(scene, INFO_*)` | Properties of `BossScene`: `TimerSeconds` (`INFO_TIMER`), `TimerFrames` (`INFO_TIMERF`), `OriginalTimerFrames` (`INFO_ORGTIMERF`), `IsSpell`, `IsLastSpell`, `IsDurable`, `SpellScore`, `RemainingSteps`, `ActiveStepLifeRates`, `ActiveStepTotalMaxLife`, `ActiveStepTotalLife`, `ShootdownCount`, `BombCount` |
| `GetEnemyBossSceneObjectID()`, `GetEnemyBossObjectID()` | `BossScene.Current`, `step.Boss` / `scene.PrimaryBoss` |
| `Obj_IsDeleted(scene)` | `scene.IsDeleted` |

In a Single script the boss is made for you: skip `ObjEnemy_Create(OBJ_ENEMY_BOSS)` and `ObjEnemy_Regist`, and use `Boss`.

### Stages and packages

| Old | New |
| --- | --- |
| `InitializeStageScene()`, `SetStageIndex`, `SetStageMainScript`, `SetStagePlayerScript`, `SetStageReplayFile`, `StartStageScene()` | One call: `StageRun run = StartStage(new MyStage(), replay, player);` (replay and player are optional) |
| `GetStageSceneState()` | `run.IsFinished` |
| `GetStageSceneResult()` | `run.Result`: `Cleared`, `PlayerDown`, `BrokenOff` (`STAGE_RESULT_CLEARED`, `_PLAYER_DOWN`, `_BREAK_OFF`) |
| `TerminateStageScene()` | `run.Terminate()` |
| `FinalizeStageScene()` | Not needed; done when the stage ends |
| `PauseStageScene()`, `RunPauseScene()` | ✘ no pause scene |
| `IsReplay()` | `run.IsReplay` |
| `SaveReplay`, `LoadReplayList`, `GetValidReplayIndices`, `IsValidReplayIndex`, `GetReplayInfo` | `ReplayStore`, `ReplayFile`, `ReplayScenes.Select/Save` ([reference](api-reference.md#replays-and-packages)). The replay file format is the engine's own |

`managed/Scripts/ExRumia/ExRumiaPackage.cs` is a ported package (title, stage loop, replay select and save, end screen); read it
next to `ExRumia_Package_Main.txt` in the original distribution.

## Functions by family

### Stage information and the player

| Old | New | |
| --- | --- | --- |
| `GetStgFrameLeft()`, `Top()`, `Width()`, `Height()` | `Stage.Frame.X`, `.Y`, `.Width`, `.Height`; `Stage.FrameWidth`, `Stage.FrameHeight` | ✔ |
| `GetScore()`, `AddScore(n)` | `Stage.Score`, `Stage.AddScore(n)` | ✔ |
| `GetGraze()`, `GetPoint()` and their `Add` | `Stage.Graze`, `Stage.Point`, `Stage.AddGraze`, `Stage.AddPoint` | ✔ |
| `GetPlayerObjectID()` | `Player.Current` (null before the player exists) | ✔ |
| `GetPlayerX()`, `GetPlayerY()` | `Player.Current!.X`, `.Y` | ✔ |
| `GetPlayerLife()`, `GetPlayerSpell()`, `GetPlayerPower()` and `SetPlayer...` | `Player.Life`, `.Spell`, `.Power` (get/set) | ✔ |
| `GetPlayerState()` | `Player.State`: `Normal`, `Hit`, `Down`, `End` | ✔ |
| `GetPlayerInvincibilityFrame()`, `SetPlayerInvincibilityFrame(n)` | `Player.InvincibilityFrame`, `SetInvincibilityFrame(n)` | ✔ |
| `GetEnemyIntersectionPosition(x, y, 1)` | `Stage.NearestEnemyPosition(x, y)` | ≈ only the nearest one; returns null if none |
| `GetVirtualKeyState(VK_x)` | `Player.GetKeyState(VirtualKey.x)` | ✔ |
| `GetKeyState(KEY_x)`, mouse functions | | ✘ |
| `rand`, `rand_int` | `Stage.Rand`, `Stage.RandInt` | ✔ |
| `GetCurrentScriptDirectory`, `GetModuleDirectory` | `ScriptDirectory`; module-relative paths are plain relative paths (the engine's folder is the base) | ✔ |
| `GetScreenWidth()`, `GetScreenHeight()`, `GetCurrentFps()`, window functions | | ✘ the screen is 640 x 480 and the game runs at 60 |
| `WriteLog(text)` | `Console.Error.WriteLine(text)` | ≈ |
| `GetCommonData` family | [`CommonData`](#common-data) | |

### Common data

| Old | New |
| --- | --- |
| `SetCommonData(k, v)`, `GetCommonData(k, d)` | `CommonData.Set(k, v)`, `CommonData.Get(k, d)` |
| `SetAreaCommonData(a, k, v)`, `GetAreaCommonData(a, k, d)` | `CommonData.Set(k, v, a)`, `CommonData.Get(k, d, a)` |
| `DeleteCommonData(k)`, `DeleteAreaCommonData(a, k)` | `CommonData.Remove(k, a)` |
| `ClearCommonData()`, `ClearAreaCommonData(a)`, `DeleteWholeAreaCommonData(a)` | `CommonData.ClearAll()` / `ClearArea(a)` |
| `IsCommonDataAreaExists(a)` and the key test | `CommonData.ContainsArea(a)`, `Contains(k, a)` |
| `GetCommonDataAreaKeyList()`, `GetCommonDataValueKeyList(a)` | `CommonData.AreaNames`, `Keys(a)` |
| `SaveCommonDataAreaA1(a)`, `LoadCommonDataAreaA1(a)` (and `A2` with a path) | `CommonData.Save(path, a)`, `CommonData.Load(path, a)`; `A1` picked a path for you, now you pass one |
| `CreateCommonDataArea`, `CopyCommonDataArea` | Areas are created on first `Set`; there is no copy (✘) |

Values are numbers, bools, strings and `object[]` of those. A saved file of the old engine cannot be loaded.

### Shots

| Old | New | |
| --- | --- | --- |
| `LoadEnemyShotData(path)`, `LoadPlayerShotData(path)` | `Shot.LoadEnemyShotData(path)`, `Shot.LoadPlayerShotData(path)` | ✔ |
| `DS_*` constants (`#include Default_ShotConst.txt`) | `DS.*` (without the prefix) | ✔ |
| `CreateShotA1(x, y, speed, angle, graphic, delay)` | `Shot.CreateA1(x, y, speed, angle, graphic, delay)` | ✔ returns `Shot?` |
| `CreateShotA2(x, y, speed, angle, accel, maxSpeed, graphic, delay)` | `Shot.CreateA2(...)` (an overload adds angular velocity) | ✔ |
| `CreateShotB1(x, y, speedX, speedY, graphic, delay)` | `Shot.CreateB1(...)` | ✔ |
| `CreateShotOA1`, `OB1`, `A2`/`B2` variants relative to an object, `CreateShotU1` | | ✘ compute the position yourself; for an angle relative to an object use `shot.AddPattern(frame, ..., relativeTo: obj)` |
| `CreateLooseLaserA1`, `CreateStraightLaserA1`, `CreateCurveLaserA1` | `Shot.CreateLooseLaser`, `CreateStraightLaser`, `CreateCurveLaser` | ✔ same argument order |
| `CreatePlayerShotA1(x, y, speed, angle, damage, penetration, graphic)` | `Shot.CreatePlayerShot(...)` | ✔ |
| `DeleteShotAll(type, to)` | `Shot.DeleteInCircle(type, effect, ShotOwner.Enemy, 0, 0)` | ≈ no radius means the whole playfield; the centre is still required |
| `DeleteShotInCircle(type, to, x, y, r)` | `Shot.DeleteInCircle(type, effect, ShotOwner.Enemy, x, y, r)` | ✔ |
| `GetShotCount(...)` | `Shot.Count` | ≈ total of both owners |
| `ObjShot_Create` + `_SetGraphic` / `_SetDamage` / `_SetPenetration` + `_Regist` | `Shot.CreatePlayerShot(...)` for player shots; enemy shots through `Create*` | ✘ no instance setters |
| `ObjShot_Set*`/`Get*` (delay, auto-delete, spell resist, item change, intersection toggles, ...) | | ✘ |
| `ObjLaser_*`, `ObjStLaser_*`, `ObjLooseLaser_*`, `ObjCrLaser_*` | | ✘ set length and width in the `Create*` call |

### Pattern shots

The `ObjPatternShot_*` functions map to members of `PatternShot` almost one to one; see the sample
`managed/Scripts/Samples/SampleB.cs`.

| Old | New |
| --- | --- |
| `ObjPatternShot_Create()`, `Obj_Clone(p)`, `Obj_Delete(p)` | `PatternShot.Create()`, `p.Clone()`, `p.Delete()` |
| `_SetParentObject(p, obj)` | `p.Parent = obj` |
| `_SetPatternType(p, PATTERN_RING)` | `p.Pattern = PatternType.Ring` |
| `_SetShotType(p, OBJ_SHOT)` | `p.Kind = PatternShotKind.Shot` (also `LooseLaser`, `StraightLaser`, `CurveLaser`) |
| `_SetGraphic`, `_SetDelay`, `_SetInitialBlendMode` | `p.Graphic`, `p.Delay`, `p.InitialBlend` |
| `_SetShotCount(p, way, stack)` | `p.SetShotCount(way, stack)` |
| `_SetSpeed(p, base, arg)`, `_SetAngle(p, base, arg)` | `p.SetSpeed(base, arg)`, `p.SetAngle(base, arg)` |
| `_SetBasePoint`, `_SetBasePointOffset`, `_SetBasePointOffsetCircle` | `p.SetBasePoint`, `p.SetBasePointOffset`, `p.SetBasePointOffsetCircle` |
| `_SetShootRadius`, `_SetLaserParameter` | `p.ShootRadius`, `p.SetLaserParameter(width, length)` |
| `_AddTransform(p, TRANSFORM_x, ...)`, `_SetTransform(p, slot, TRANSFORM_x, ...)` | `p.AddTransform(TransformType.X, ...)`, `p.SetTransform(slot, TransformType.X, ...)` |
| `_Fire(p)` / `_FireReturn(p)` | `p.Fire()`; it always returns the `Shot[]` |
| `BASEPOINT_RESET` | `PatternShot.BasePointReset` |

### Movement

`ObjMove_*` functions apply to enemies, shots, items and the player; they are members of `StgObject`.

| Old | New | |
| --- | --- | --- |
| `ObjMove_SetX(o, v)`, `_SetY`, `_SetPosition(o, x, y)` | `o.X = v`, `o.Y = v`, both | ✔ |
| `ObjMove_GetX(o)`, `_GetY(o)` | `o.X`, `o.Y` | ✔ |
| `ObjMove_SetSpeed`, `_GetSpeed` | `o.Speed` | ✔ |
| `ObjMove_SetAngle`, `_GetAngle` | `o.DirectionAngle` | ✔ degrees |
| `ObjMove_SetDestAtFrame(o, x, y, frames)` | `o.MoveTo(x, y, frames)` | ✔ the optional third `lerp` argument takes a `LerpType` |
| `ObjMove_AddPatternA1(o, frame, speed, angle)` | `o.AddPattern(frame, speed, angle)` | ✔ |
| `ObjMove_AddPatternA2` ... `A5` | `o.AddPattern(frame, speed: ..., angle: ..., acceleration: ..., maxSpeed: ..., angularVelocity: ..., angularAcceleration: ..., angularMax: ..., shotDataId: ..., relativeTo: obj)` | ≈ name the values you set; the others keep their current value |
| `ObjMove_SetAcceleration`, `_SetMaxSpeed`, `_SetAngularVelocity`, ... | `o.AddPattern(frame, acceleration: ...)` | ≈ no direct setter; the change happens after `frame` frames, so check the first frames if you pass 0 |
| `ObjMove_SetDestAtSpeed`, `_SetDestAtWeight` | | ✘ compute the movement in a task, or use `MoveTo` with a `LerpType` |
| `ObjMove_SetProcessMovement`, ... | | ✘ |
| `NO_CHANGE` | `StgObject.NoChange` | ✔ |

### Enemies and bosses

| Old | New | |
| --- | --- | --- |
| `ObjEnemy_Create(OBJ_ENEMY)` + `ObjEnemy_Regist` | `Enemy.Create()` (no registration step) | ✔ |
| `ObjEnemy_Create(OBJ_ENEMY_BOSS)` + `_Regist` in a Single script | `Boss` (made by the scene) | ≈ |
| `ObjEnemy_GetInfo(e, INFO_LIFE)` | `e.Life` | ✔ |
| `ObjEnemy_GetInfo(e, ...)` with another `INFO_` | `e.LifeDelta` for the change in life | ✘ the rest |
| `ObjEnemy_SetLife`, `_AddLife` | `e.Life = v`, `e.AddLife(d)` | ✔ |
| `ObjEnemy_SetIntersectionCircleToShot(e, x, y, r)` | `e.SetIntersectionCircleToShot(x, y, r)` | ✔ call it every frame |
| `ObjEnemy_SetIntersectionCircleToPlayer(e, x, y, r)` | `e.SetIntersectionCircleToPlayer(x, y, r)` | ✔ call it every frame |
| `ObjEnemy_SetDamageRate(e, shot, spell)` | `e.SetDamageRate(shot, spell)` | ✔ |
| `ObjPrim_SetTexture(e, path)`, `ObjSprite2D_SetSourceRect(e, ...)`, `_SetDestRect`, `_SetDestCenter` | `e.SetTexture(path)`, `e.SetSourceRect(RectF)`, `e.SetDestRect(RectF)`, `e.SetDestCenter()` | ✔ rects are `RectF(x, y, w, h)`; `RectF.FromLTRB` for the old form |
| `Obj_Delete(e)`, `Obj_IsDeleted(e)` | `e.Delete()`, `e.IsDeleted` | ✔ |

### Player and bombs

| Old | New |
| --- | --- |
| `ObjPlayer_AddIntersectionCircleA1(p, x, y, hit, graze)` | `Player.AddIntersectionCircle(x, y, hit, graze)` |
| `CreatePlayerShotA1(...)` | `Shot.CreatePlayerShot(...)` |
| `SetPlayerSpell`, `SetPlayerInvincibilityFrame` | `player.Spell = n`, `player.SetInvincibilityFrame(n)` |
| `ObjSpell_Create()` + `_Regist` | `SpellArea.Create()` |
| `ObjSpell_SetDamage`, `_SetEraseShot`, `_SetIntersectionCircle` | `area.Damage`, `area.EraseShot`, `area.SetCircle(x, y, r)` (set every frame) |
| `CallSpell()`, `GetSpellManageObject()` | Handled by the player script: `OnPlayerSpell()` then `Player.EndSpell()` |

A player script is a `PlayerScript` with `Create()` and `Run(tasks)`; the bundled `RumiaPlayer.cs` is a port of the default player
and shows the pieces (pose by key, shot controller, slow-move homing shot, bomb, hit explosion).

### Items

| Old | New |
| --- | --- |
| `LoadItemData(path)` | `Item.LoadItemData(path)` |
| `CreateItemA1(type, x, y, score)` | `Item.CreateA1(ItemType.X, x, y, score)` |
| `CreateItemU1(id, x, y, score)` | `Item.CreateCustomA1(id, x, y, score)` |
| `CreateItemScore(score, x, y)` | `Item.CreateScore(score, x, y)` |
| `ObjItem_*` | ✘ |

### Rendering

Create the object with `new` and set properties; there is no `ObjXxx_Create` call and no `Regist`. A property replaces each
setter.

| Old | New | |
| --- | --- | --- |
| `ObjPrim_Create(OBJ_SPRITE_2D)` | `new Sprite2D()` | ✔ |
| `ObjPrim_Create(OBJ_SPRITE_LIST_2D)`, `OBJ_SPRITE_3D`, `OBJ_PRIMITIVE_2D`, `OBJ_PRIMITIVE_3D` | `new SpriteList2D()`, `new Sprite3D()`, `new Primitive2D()`, `new Primitive3D()` | ✔ |
| `ObjPrim_Create(OBJ_PARTICLE_LIST_2D)`, `OBJ_PARTICLE_LIST_3D` | `new ParticleList2D()`, `new ParticleList3D()` | ✔ |
| `ObjMesh_Create()`, `ObjMesh_Load(m, path)` | `new Mesh()`, `m.Load(path)` | ≈ no `.mqo`; glTF, fbx, obj and others load |
| `ObjText_Create()` | `new Text()` | ✔ |
| `ObjPrim_Create(OBJ_TRAJECTORY_3D)` | `new Trajectory3D()` | ✔ |
| `Obj_Delete(o)` | `o.Delete()` | ✔ |
| `Obj_SetVisible(o, b)` | `o.Visible = b` | ✔ |
| `Obj_SetRenderPriority(I)(o, p)` | `o.Layer`, `o.SubLayer` | ≈ see [drawing order](#drawing-order) |
| `ObjRender_SetX/Y/Z(o, v)`, `_SetPosition(o, x, y, z)` | `o.Position = new Vector3(x, y, z)` | ✔ assign the whole vector |
| `ObjRender_GetX/Y/Z(o)` | `o.Position.X` ... | ✔ |
| `ObjRender_SetAngleX/Y/Z`, `_SetAngleXYZ` | `o.AngleX/Y/Z`, `o.Angle` | ✔ degrees |
| `ObjRender_SetScaleX/Y/Z`, `_SetScaleXYZ` | `o.Scale = new Vector3(x, y, z)` | ✔ |
| `ObjRender_SetColor(o, r, g, b)`, `_SetAlpha(o, a)` | `o.Color = new Rgb(r, g, b)`, `o.Alpha = a` | ✔ |
| `ObjRender_SetBlendType(o, BLEND_x)` | `o.BlendMode = BlendMode.X` | ✔ |
| `ObjRender_SetPermitCamera(o, b)` | `Text.PermitCamera` | ≈ only text objects |
| `ObjRender_SetZWrite`, `_SetZTest`, `_SetCullingMode` | `o.ZWrite`, `o.ZTest`, `o.CullingMode` | ✔ |
| `ObjRender_SetVertexShaderRenderingMode` | | ✘ |
| `ObjPrim_SetTexture(o, path)` | `o.SetTexture(path)` | ✔ |
| `ObjPrim_SetPrimitiveType(o, PRIMITIVE_x)` | `o.PrimitiveType = PrimitiveType.X` | ≈ no point list or triangle fan |
| `ObjPrim_SetVertexCount`, `_SetVertexPosition`, `_SetVertexUV`, `_SetVertexUVT`, `_SetVertexColor`, `_SetVertexAlpha` | `o.VertexCount`, `o.SetVertexPosition(i, x, y, z)`, `SetVertexUV`, `SetVertexUVT`, `SetVertexColor(i, r, g, b)`, `SetVertexAlpha(i, a)` | ✔ |
| `ObjPrim_GetVertexCount`, `_GetVertexPosition` | keep your own copy | ✘ |
| `ObjSprite2D_SetSourceRect(o, l, t, r, b)`, `_SetDestRect`, `_SetDestCenter` | `o.SourceRect = RectF.FromLTRB(l, t, r, b)`, `o.DestRect = ...`, `o.SetDestCenter()` | ✔ note the rectangle form |
| `ObjSprite3D_*` | `Sprite3D` has `SourceRect`, `DestRect`, `Billboard`, `SetSourceDestRect` | ✔ |
| `ObjSpriteList2D_AddVertex`, `_ClearVertexCount`, `_CloseVertex`, `_SetSourceRect`, `_SetDestRect`, `_SetDestCenter` | The same names as methods and properties | ✔ |
| `ObjText_SetText` | `t.Content = ...` | ✔ |
| `ObjText_SetFontSize`, `_Bold`, `_ColorTop`, `_ColorBottom`, `_BorderType`, `_BorderWidth`, `_BorderColor`, `_MaxWidth`, `_MaxHeight`, `_LinePitch`, `_SidePitch`, `_HorizontalAlignment`, `_VerticalAlignment`, `_SyntacticAnalysis` | `FontSize`, `FontBold`, `FontColorTop`, `FontColorBottom`, `FontBorderType`, `FontBorderWidth`, `FontBorderColor`, `MaxWidth`, `MaxHeight`, `LinePitch`, `SidePitch`, `HorizontalAlignment`, `VerticalAlignment`, `SyntacticAnalysis` | ✔ |
| `ObjText_GetTotalWidth/Height` | `t.TotalWidth`, `t.TotalHeight` | ✔ |
| `ObjText_SetFontType(t, "name")` | | ✘ the engine picks a system font |
| `ObjRender_SetRelativeObject` | `o.RelativeObject = other` | ✔ |
| `ObjShader_*`, `SetShaderI`, `ResetShaderI`, `ObjRender_SetShader` | `o.SetShader(path)`, `o.ResetShader()` | ≈ [GLSL](#not-available-and-what-to-do-instead), not HLSL |

### Camera, fog, render-to-texture

| Old | New | |
| --- | --- | --- |
| `SetCameraFocusX/Y/Z`, `SetCameraRadius`, `SetCameraElevationAngle`, `SetCameraAzimuthAngle` | `Camera.Focus`, `Camera.Radius`, `Camera.ElevationAngle`, `Camera.AzimuthAngle`, or `Camera.Set(...)` | ✔ |
| `SetCameraYaw`, `_Pitch`, `_Roll`, `SetCameraPerspectiveClip` | | ✘ |
| `Set2DCameraFocusX/Y`, `Reset2DCamera`, `Set2DCameraRatio`, `Set2DCameraAngleZ` | | ✘ |
| `SetFogParam(start, end, r, g, b)` | `Fog.Set(start, end, r, g, b)` | ✔ |
| `SetFogEnable(false)` | `Fog.Disable()` | ✔ |
| `RenderToTextureA1(name, min, max, clear)` | `RenderTexture.Render(name, layer, subMin, subMax, clear)` | ≈ priorities become a layer and sub-layers |
| `RenderToTextureB1(name, obj, clear)` | `RenderTexture.RenderObject(name, obj, clear)` | ✔ |
| `SetInvalidRenderPriorityA1(min, max)` | `RenderTexture.SetSubLayersVisible(layer, min, max, false)` | ≈ |
| `ClearInvalidRenderPriority()` | `RenderTexture.ClearHiddenSubLayers()` | ✔ |
| `GetReservedRenderTargetName(i)` | `RenderTexture.Reserved(i)` | ✔ |
| `GetTransitionRenderTargetName`, `RenderSceneToTransitionTexture`, `SaveSnapShot...`, `SaveRenderedTexture...` | | ✘ |
| `LoadTexture`, `RemoveTexture`, `LoadTextureInLoadThread`, `LoadMesh` | | ✘ not needed: loaded on first use |

### Sound

| Old | New | |
| --- | --- | --- |
| `LoadSound(path)` | `Sound.Preload(path)` | ✔ |
| `PlayBGM(path, loopStart, loopEnd)` | `Sound.PlayBgm(path, loopStart, loopEnd)` | ✔ seconds |
| `PlaySE(path)` | `Sound.PlaySe(path)` | ✔ |
| `StopSound(path)`, `RemoveSound(path)` | `Sound.Stop(path)`, `Sound.Unload(path)` | ✔ |
| `ObjSound_Create`, `_Load` | `Sound.Create(path, division)` | ✔ load and create are one step |
| `ObjSound_Play`, `_Stop`, `_IsPlaying` | `s.Play()`, `s.Stop()`, `s.IsPlaying` | ✔ |
| `ObjSound_SetVolumeRate(s, percent)` | `s.Volume = ratio` | ≈ **a ratio (1 = full), not a percentage** |
| `ObjSound_SetPanRate(s, percent)` | `s.Pan = x` | ≈ -1 to 1, not a percentage |
| `ObjSound_SetFade`, `_SetLoopEnable`, `_SetLoopTime`, `_SetSoundDivision` | `s.Fade(rate)`, `s.Loop`, `s.SetLoopTime(start, end)`, `s.Division` | ✔ |
| The per-division volume functions of ph3sx | `Sound.SetDivisionVolume(SoundDivision.Bgm, v)` | ≈ a ratio |
| `Obj_Delete(s)` | `s.Dispose()` | ✔ |

## Constants

| Old | New |
| --- | --- |
| `DS_*` | `DS.*` |
| `BLEND_NONE`, `_ALPHA`, `_ADD_RGB`, `_ADD_ARGB`, `_MULTIPLY`, `_SUBTRACT`, `_SHADOW`, `_INV_DESTRGB` | `BlendMode.None`, `Alpha`, `AddRgb`, `AddArgb`, `Multiply`, `Subtract`, `Shadow`, `InvDestRgb` |
| `PATTERN_FAN`, `_FAN_AIMED`, `_RING`, `_RING_AIMED`, `_ARROW`, `_ARROW_AIMED`, `_POLYGON`, `_POLYGON_AIMED`, `_ELLIPSE`, `_ELLIPSE_AIMED`, `_SCATTER_ANGLE`, `_SCATTER_SPEED`, `_SCATTER`, `_LINE`, `_LINE_AIMED`, `_ROSE`, `_ROSE_AIMED` | `PatternType.Fan`, `FanAimed`, `Ring`, ... the same names in PascalCase |
| `OBJ_SHOT`, `OBJ_LOOSE_LASER`, `OBJ_STRAIGHT_LASER`, `OBJ_CURVE_LASER` (pattern shot types) | `PatternShotKind.Shot`, `LooseLaser`, `StraightLaser`, `CurveLaser` |
| `TRANSFORM_*` | `TransformType.*` |
| `TYPE_ALL`, `TYPE_SHOT`, `TYPE_CHILD` | `ShotDeleteType.All`, `ShotOnly`, `Child` |
| `TYPE_IMMEDIATE`, `TYPE_FADE`, `TYPE_ITEM` | `ShotDeleteEffect.Immediate`, `Fade`, `ConvertToItem` |
| `ITEM_1UP`, `ITEM_1UP_S`, `ITEM_SPELL`, `ITEM_SPELL_S`, `ITEM_POWER`, `ITEM_POWER_S`, `ITEM_POINT`, `ITEM_POINT_S`, `ITEM_SCORE` | `ItemType.OneUp`, `OneUpSmall`, `Spell`, `SpellSmall`, `Power`, `PowerSmall`, `Point`, `PointSmall`, `ScoreText` (`ItemType.Bonus` also exists) |
| `KEY_FREE`, `KEY_PUSH`, `KEY_PULL`, `KEY_HOLD` | `KeyState.Free`, `Push`, `Pull`, `Hold` |
| `VK_LEFT`, `_RIGHT`, `_UP`, `_DOWN`, `_OK`, `_CANCEL`, `_SHOT`, `_SPELL`, `_SLOWMOVE`, `_USER1`, `_USER2`, `_PAUSE` | `VirtualKey.Left`, `Right`, `Up`, `Down`, `Ok`, `Cancel`, `Shot`, `Bomb`, `SlowMove`, `User1`, `User2`, `Pause` |
| `STATE_NORMAL`, `_HIT`, `_DOWN`, `_END` (player) | `PlayerState.Normal`, `Hit`, `Down`, `End` |
| `STAGE_RESULT_CLEARED`, `_PLAYER_DOWN`, `_BREAK_OFF` | `StageResult.Cleared`, `PlayerDown`, `BrokenOff` |
| `PRIMITIVE_TRIANGLELIST`, `_TRIANGLESTRIP`, `_LINELIST`, `_LINESTRIP` | `PrimitiveType.TriangleList`, `TriangleStrip`, `LineList`, `LineStrip` |
| `BORDER_NONE`, `_FULL`, `_SHADOW` | `TextBorderType.None`, `Full`, `Shadow` |
| `ALIGNMENT_LEFT`, `_RIGHT`, `_CENTER`, `_TOP`, `_BOTTOM` | `TextAlignment.Left`, `Right`, `Center`, `Top`, `Bottom` |
| `LERP_*` | `LerpType.*` (`Linear`, `Smooth`, `Smoother`, `Accelerate`, `Decelerate`, `CubicIn`, `CubicOut`, `SineIn`, `SineOut`) |
| `NO_CHANGE` | `StgObject.NoChange` |
| `ID_INVALID` | `null` |

## Drawing order

The old render priority was a number from 0 to 1 (or 0 to 100 with the `I` functions). The new API has a **layer** and a
**sub-layer**. Convert like this, using the integer form of the priority `p` (0.65 is 65):

| Old priority | Layer | Coordinates |
| --- | --- | --- |
| below 20 | `RenderLayer.Background` | screen |
| 20 to 79 | `RenderLayer.World` | playfield |
| 80 and above | `RenderLayer.Stage` | screen |

This is the split the old engine made by default, when the 2D camera applied only to the playfield's priority range.

Then set `SubLayer = p`. Order within your own objects stays the same. Where they stand relative to what the engine draws is
different, because the engine's objects sit at fixed sub-layers in the world layer: items 10, shots 20, the player 30,
enemies 40. Check by eye anything that has to be above or below a bullet, and adjust. The bundled ports used, for example:
background art at 2 to 3, the player's effects at 47 and 48 (over enemies), and a flash effect at 45.

For `RenderToTextureA1(name, min, max, clear)` and `SetInvalidRenderPriorityA1(min, max)` use the layer and the sub-layer range
you gave your objects (the motion blur sample draws `RenderLayer.World`, sub-layers 0 to 99, which covers its old 20 to 79).

## Not available, and what to do instead

These are the old features I know are missing. If a script depends on one, decide before you start whether to leave it out,
re-create it, or wait for it to be added.

| Old feature | What to do |
| --- | --- |
| Shot instance functions `ObjShot_*` (graphic, damage, penetration, delay, spell resist, item change, intersection toggles) | Pick the `Shot.Create*` variant that sets what you need. Player shots: `CreatePlayerShot` has damage and penetration |
| Laser instance functions `ObjLaser_*`, `ObjStLaser_*`, `ObjLooseLaser_*`, `ObjCrLaser_*` | Set length and width in the `Create*` call; delete and re-create to change them |
| `CreateShotOA1`/`OB1`/`U1` and relatives | Compute the position yourself |
| `ObjMove_SetDestAtSpeed`, `_SetDestAtWeight`, direct acceleration/angular setters | `MoveTo` with a `LerpType`, `AddPattern(frame, ...)`, or move the object yourself every frame by setting `X`, `Y` |
| `ObjEnemy_GetInfo` other than life | Track it yourself; `LifeDelta` gives the change |
| `ObjItem_*` | Not available |
| Shader objects (`ObjShader_*`, HLSL files) and the shader samples (`SamplePS*`, `SampleVS*`, `SampleRC*`) | The renderer is OpenGL: `SetShader(path)` takes a GLSL program that follows the contract of the built-in shaders (`source/DnhExecutor/Graphics/shaders/`). HLSL has to be rewritten, and uniforms cannot be set from a script yet |
| `ObjFile`, `ObjFileT`, `ObjFileB` (text and binary files) | Use `System.IO`. Keep stage logic independent of files so replays stay deterministic |
| `Set2DCamera*`, camera yaw/pitch/roll, perspective clip | Move the objects yourself, or use the orbit camera |
| Pause scene, `PauseStageScene`, `RunPauseScene` | Not available |
| `GetKeyState(KEY_*)`, mouse, window and screen functions | Use virtual keys (`VirtualKey.User1`, `User2` for custom buttons) |
| `RenderSceneToTransitionTexture` and screenshots | Not available; `RenderTexture` can capture playfield layers |
| `ObjText_SetFontType` and per-glyph rendering | Not available; text uses the engine's font chain |
| `@Finalize`, `@Loading`, `@BackGround` | `try`/`finally`; `Initialize`; start a background task in `Initialize` |
| `NotifyEvent` between scripts, `Obj_SetValue` | Call methods and use fields |
| `.mqo` meshes | Convert to glTF, fbx or obj |

If a function you rely on is not in the tables, assume it is missing. The API reference is the complete list of what exists.

## Pitfalls

Things that compile fine and behave differently:

1. **Integer division.** `(a + b) / 2` with `int`s truncates. Use `double` or `2.0`. Old numbers were all doubles.
2. **`@MainLoop` is not a loop any more.** Without `while (true)` and `yield return null;` the script runs one pass and ends.
3. **A forgotten `AddTask` or `yield return`.** `TShot();` as a statement creates an iterator and throws it away. Write
   `AddTask(TShot());` or `yield return TShot();`.
4. **`let` in `@MainLoop` used to reset every frame.** A C# local persists, so code that relied on the reset (`let moved = false;`
   at the top of the pass) needs the assignment moved into the loop.
5. **Angles.** `Shot.CreateA1` takes the angle as a `float` and the pattern API takes `double`. `Deg.*` returns `double`: cast to
   `(float)` where a call asks for one.
6. **`Position` is a struct.** `obj.Position.X = 5` does not compile and would not work if it did. Assign a whole `Vector3`, or
   keep your own `x`, `y`, `z`.
7. **Rectangles.** The old rect was left, top, right, bottom; `RectF` is x, y, width, height. Use `RectF.FromLTRB`.
8. **Null shots.** `Shot.Create*` returns null when the cap (10000) is reached; use `shot?.AddPattern(...)`.
9. **Hit circles are per frame.** `SetIntersectionCircleToShot`/`ToPlayer` and `SpellArea.SetCircle` must be called in every frame, as before.
10. **Objects outlive scripts.** A deleted C# reference does not delete the engine object; call `Delete()`.
11. **Volumes and pans** are ratios, not percentages.
12. **Culture.** `ToString()` and `double.Parse` follow the machine's locale. Pass `CultureInfo.InvariantCulture`.
13. **Randomness and time.** `System.Random`, `DateTime.Now` and similar break replays. Use `Stage.Rand`.
14. **Rounding.** `Math.Round(2.5)` is 2. Pass `MidpointRounding.AwayFromZero` for the old rounding.
15. **Drawing order.** See [drawing order](#drawing-order); items, shots, the player and enemies sit at fixed sub-layers.

## Mechanical substitutions

Search-and-replace patterns that save typing. They are not a converter: review every result, since the argument forms
differ in places the patterns cannot see. Variable `o` stands for an object variable.

| Find (regular expression) | Replace with |
| --- | --- |
| `ObjMove_GetX\((\w+)\)` | `$1.X` |
| `ObjMove_GetY\((\w+)\)` | `$1.Y` |
| `ObjMove_SetX\((\w+),\s*(.+?)\);` | `$1.X = $2;` |
| `ObjMove_SetSpeed\((\w+),\s*(.+?)\);` | `$1.Speed = $2;` |
| `ObjMove_SetAngle\((\w+),\s*(.+?)\);` | `$1.DirectionAngle = $2;` |
| `Obj_Delete\((\w+)\);` | `$1.Delete();` |
| `Obj_IsDeleted\((\w+)\)` | `$1.IsDeleted` (STG objects only) |
| `Obj_SetVisible\((\w+),\s*(.+?)\);` | `$1.Visible = $2;` |
| `ObjRender_SetAlpha\((\w+),\s*(.+?)\);` | `$1.Alpha = $2;` |
| `ObjRender_SetColor\((\w+),\s*(.+?),\s*(.+?),\s*(.+?)\);` | `$1.Color = new Rgb($2, $3, $4);` |
| `ObjPrim_SetTexture\((\w+),\s*(.+?)\);` | `$1.SetTexture($2);` |
| `CreateShotA1\(` | `Shot.CreateA1(` (then check the casts) |
| `DS_([A-Z0-9_]+)` | `DS.$1` |
| `GetPlayerX\(\)`, `GetPlayerY\(\)` | `Player.Current!.X`, `Player.Current!.Y` |
| `\byield;` | `yield return null;` |
| `\bwait\((.+?)\);` | `yield return Frames($1);` |
| `\batan2\(`, `\bsin\(`, `\bcos\(` | `Deg.Atan2(`, `Deg.Sin(`, `Deg.Cos(` |
| `\brand\(` | `Stage.Rand(` |

Remember that `yield return` is only valid inside a method that returns `IEnumerable<object?>`.
