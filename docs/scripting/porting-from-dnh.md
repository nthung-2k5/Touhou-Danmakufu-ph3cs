# Porting scripts from Danmakufu (.dnh)

The old script language and its VM are gone. A script written in it does not run here and there is no converter; you rewrite it in
Luau against the library in this repository (`require("@std/...")`, see the [API reference](api-reference.md)). This page is the
guide for doing that.

The library is a **partial** port of the old function list: it covers what the bundled ph3sx samples, the ExRumia package and the
default player use, which is most of what ordinary boss, stage and player scripts need. [Not available](#not-available-and-what-to-do-instead)
lists the gaps I know of, with a workaround. Read it before you start.

## The mental model

| Old language | Luau here |
| --- | --- |
| A text file with a header (`#TouhouDanmakufu[Single]`, `#Title[...]`) | A file that starts with `--@kind single`, `--@title ...` comment lines |
| `#include "..."` | `require("./other")` (relative), `require("@std/x")` (library); `DS_*` shot constants are `DS.*` from `@std/ds` |
| `@Initialize`, `@MainLoop`, `@Event`, `@Finalize` | A returned table with `initialize(self)` and `mainLoop(self)`; events are `on...` methods; no finalizer (clean up at the end of `mainLoop`) |
| `@MainLoop` runs again every frame | `mainLoop` runs once as a task: you write the `while true do` and the `yield()` |
| Objects are numbers (IDs) | Objects are Lua tables; the "ID" is the reference |
| `ObjXxx_DoThing(obj, ...)` | `obj:doThing(...)`, or a property (`obj.x = 10`) |
| `task`, `yield;`, `wait(n)` | `task.spawn(fn, ...)`, `yield()`, `task.wait(n)` - any function can wait, there is no special syntax |
| Every number is a double | Every number is a double (and `//` is the integer division); use `math.fround` where float rounding matters |
| `CreateShotA1(...)` in a loop, one bullet per call | `Shot.fire(x, y, { style, delay, shape, motion })`: one call for a ring or a fan, returns the shots |
| A Single script creates its own boss `ObjEnemy` | The boss scene creates it: `self.boss` exists in `initialize` |

## Workflow

1. **Triage.** Check the functions the script uses against [Not available](#not-available-and-what-to-do-instead). Shader scripts,
   scripts that read raw keys or the mouse, and scripts that build shots by hand with `ObjShot_Create` need more than a translation.
2. **Pick the kind.** `#TouhouDanmakufu[Single]` becomes `--@kind single` (a `BossStep` class); `Plural` builds a `BossScene` of steps
   (`--@kind plural`); `Stage` is `--@kind stage`; `Package` is `--@kind package` with `--@stage false`; `Player` is `--@kind player`.
   See [Kinds of script](luau.md#kinds-of-script).
3. **Translate the structure**: the header to `--@` lines, the boss answers of `@Event` (`EV_REQUEST_LIFE`, `_TIMER`, `_IS_SPELL`, ...) to
   fields of the step (`life`, `timerSeconds`, `isSpell`, `spellScore`), `@Initialize` to `initialize`, `@MainLoop` to `mainLoop` with its
   loop and `yield()` written out. Each old `task` becomes a function started with `task.spawn`.
4. **Translate the calls** with the tables below. Keep the old names while you do; rename afterwards.
5. **Run and compare.** Edit and save: the stage restarts on the new code. Compare the first minute against the original: shot counts,
   angles, timing and drawing order are the usual differences.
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

In Luau (`script/sample/SampleA02.lua` is the real file; `SampleBoss.lua` there makes the boss fly in and registers the hit circles):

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

| Old | Luau |
| --- | --- |
| `let x = 1;` / `var x = 1;` | `local x = 1` |
| `if(a) { } else if(b) { } else { }` | `if a then ... elseif b then ... else ... end` |
| `loop { }`, `loop(n) { }`, `while(c) { }` | `while true do ... end`, `for _ = 1, n do ... end`, `while c do ... end` |
| `ascent(i in 0..n) { }` | `for i = 0, n - 1 do ... end` (the old range excludes `n`; Lua's includes it) |
| `descent(i in 0..n) { }` | `for i = n - 1, 0, -1 do ... end` |
| `alternative(x) case(1) { } others { }` | `if x == 1 then ... else ... end` |
| `a ~ b` (concatenate), `length(a)` | `a .. b`, `#a` |
| `a[i]` (arrays start at 0) | `a[i + 1]` (tables start at 1) |
| `a == b`, `a != b`, `!a`, `a && b` | `a == b`, `a ~= b`, `not a`, `a and b` |
| `sin(x)`, `cos(x)`, `atan2(y, x)` in degrees | `Deg.sin`, `Deg.cos`, `Deg.atan2` from `@std/deg`; plain `math.sin` takes radians |
| `rand(a, b)`, `rand_int(a, b)` | `Stage.rand(a, b)`, `Stage.randInt(a, b)` (`math.random` is removed: replays need the stage's seeded generator) |
| `function f(a) { return a; }` | `local function f(a) return a end` |
| `wait(n)` | `task.wait(n)` |

## Script structure and events

- **Header.** `#Title`, `#Text`, `#Image`, `#BackGround`, `#System`, `#Player`, `#ReplayName` become `--@title`, `--@text`, `--@image`,
  `--@background`, `--@system`, `--@players`, `--@replayName`; `--@id` names a script for `--@players` lists.
- **Boss answers.** `@Event` with `EV_REQUEST_LIFE` and friends: set `life`, `lives`, `timerSeconds`, `isSpell`, `spellScore`,
  `isLastSpell`, `isDurable` on the step.
- **Other events.** `EV_PLAYER_SHOOTDOWN`, `EV_GRAZE`, ... become signals: `Events.playerShootdown`, `Events.graze` (shot, x, y),
  `Events.playerHit`, `Events.itemGet`, ...; connect to them in `initialize` ([Events](luau.md#events)). `NotifyEvent` and
  `EV_USER` events between scripts are a `Signal.new()` of your own, shared through a module.
- **Finishing.** `CloseScript(GetOwnScriptID())` is `script.close()`; `CloseStgScene()` is `Stage.closeStage()`.
- **Child scripts.** `LoadScript` + `StartScript` + `IsCloseScript` are `Script.start(table)` and `child:isClosed()`.
- **Boss scenes.** `ObjEnemyBossScene_Create` / `_Add` / `_LoadInThread` / `_Regist` are `BossScene.new()`, `scene:add(group, step)`, and
  `task.spawn(scene.run, scene)`.
- **Stages from a package.** `InitializeStageScene` / `SetStageMainScript` / `StartStageScene` / `GetStageSceneState` / `GetStageSceneResult` /
  `TerminateStageScene` / `PauseStageScene` become `Stages.start(path, options)` and the run's `isFinished()`, `result()`, `terminate()`,
  `setPaused()`. The title, end, pause, replay save and replay select screens are `TextMenu`, `ReplayScenes`, `Pause` and `Transition`
  (see `script/ExRumia/ExRumiaPackage.lua`).

## Functions by family

| Family | Old | Luau |
| --- | --- | --- |
| Stage info | `GetScore`, `AddScore`, `GetGraze`, `GetPoint`, `GetStgFrameWidth` ... | `Stage.getScore()`, `Stage.addScore(n)`, ..., `Stage.frameWidth()`, `Stage.frame()` |
| Player | `GetPlayerX`, `GetPlayerY`, `GetPlayerLife`, `GetPlayerState` ... | `Player.current().x`, `.y`, `.life`, `.state` (an `Enums.PlayerState`) |
| Shots | `CreateShotA1`, `A2`, `B1`, `CreateLooseLaserA1`, `CreateStraightLaserA1`, `CreateCurveLaserA1`, `CreatePlayerShotA1` | `Shot.fire(x, y, { style, delay, shape, motion })` (A1: `Motion.linear{ speed, angle }`; A2: `Motion.accel{ speed, angle, accel, max, spin }`; B1: `Motion.linear` with the speed and angle of the velocity), `createLooseLaser`, `createStraightLaser`, `createCurveLaser`, `createPlayerShot` |
| Shot cleanup | `DeleteShotInCircle`, `GetShotCount`, `GetShotIdInCircleA1`, `GetAllShotID` | `Shot.deleteInCircle`, `Shot.count`, `Shot.inCircle`, `Shot.all` |
| Cameras | `SetCameraYaw/Pitch/Roll`, `SetCameraMode`, `SetCameraPosLookAt`, `SetCameraPerspectiveClip`, `GetCameraX/Y/Z`, `GetCameraViewMatrix` ...; `Set2DCameraFocusX/Y`, `Set2DCameraAngleZ`, `Set2DCameraRatio/X/Y`, `Reset2DCamera`, `Get2DCamera*` | `Camera.setYaw/setPitch/setRoll`, `Camera.setMode(Camera.Mode.LookAt)`, `Camera.setLookAt`, `Camera.setPerspectiveClip`, `Camera.getPosition()`, `Camera.getViewMatrix()` ...; `Camera2D.setFocus/setFocusX/setFocusY`, `Camera2D.setAngleZ`, `Camera2D.setRatio/X/Y`, `Camera2D.reset()`, `Camera2D.getFocus()` ... (`@std/camera`). The 2D camera moves what is drawn in the stage frame up to render priority 69; the focus is in the frame's own coordinates |
| Collisions | `ObjCol_IsIntersected`, `ObjCol_GetIntersectedCount`, `ObjCol_GetListOfIntersectedEnemyID`, `ObjCol_GetListOfIntersectedShotID`, `IsIntersected_Obj_Obj`, `IsIntersected_Obj_Obj_All` | `obj.isIntersected`, `obj.intersectedCount`, `obj:intersectedEnemies()`, `obj:intersectedShots(owner)` (objects, not ids), `a:intersects(b)`, `a:intersectsAll(b)` on any stage object. As in the original the hit areas of enemies and the player are only valid in the frame they are set (`setIntersectionCircleToShot` ...), so ask in that frame |
| Curve laser nodes | `ObjCrLaser_AddNode`, `_SetNode`, `_GetNodePointerList`, `_GetNodePosition`, `_GetNodeAngle`, `_SetNodeColor`, `_SetTipDecrement` ... | `laser:addNode(x, y, angle, color, width)`, `laser:setNode(i, ...)`, `laser:nodes()`, `laser:getNode(i)` (a table with `x`, `y`, `angle`, `widthScale`, `color`), `laser:setNodeColor(i, argb)`, `laser.tipDecrement` ... Nodes are numbered from 1 at the head, not by pointer; a number holds for the frame it was looked up in |
| Shot instances | `ObjShot_SetDelay`, `_SetGraphic`, `_FadeDelete`, `_ToItem`, `_SetFrameDeleteType`, `_SetSpellFactor`, `_SetGrazeFrame`, `_SetFixedAngle`, `_SetSpinAngularVelocity`, `_SetIntersectionScaleXY`, `_SetDelay*` ... | the same names as properties and methods of the shot: `shot.delay`, `shot.graphic`, `shot:fadeDelete()`, `shot:toItem()`, `shot.deleteEffect`, `shot.spellFactor`, `shot.grazeFrame`, `shot.fixedAngle`, `shot.spin`, `shot:setHitScale(x, y)`, `shot.delayGraphic`, `shot:setDelayScale(...)`, `shot:setDelayMode(...)` ... (see `@std/shot`) |
| Laser extras | `ObjLaser_SetItemDistance`, `ObjStLaser_SetEnd`, `_SetEndGraphic`, `_SetDelayScale`, `_SetPermitExpand`, `_GetPermitExpand`, `_GetAngle` | `laser.itemDistance`, `laser:setLaserEnd(enabled, graphic)`, `laser:setLaserDelayScale(source, end)`, `laser.laserExpand`, `laser.laserAngle` |
| Shot settings and sheets | `SetShotDeleteEventEnable`, `SetShotTextureFilter`, `SetItemTextureFilter`, `GetShotDataInfoA1` | `Shot.setDeleteEvent(Enums.ShotDeleteEffect.Fade, false)`, `Shot.setTextureFilter(min, mag)`, `Item.setTextureFilter(min, mag)`, `Shot.dataInfo(graphic, player)` (one table with every field: `sourceRect`, `blend`, `delayColor`, `hitCircles` ..., or nil) |
| Enemy queries | `ObjEnemy_GetInfo` (`INFO_LIFE`, `INFO_DAMAGE_RATE`, `INFO_SHOT_HIT_COUNT`, `INFO_DAMAGE_PREVIOUS_FRAME`), `GetEnemyIntersectionPositionByIdA1/A2`, `GetAllEnemyIntersectionPosition` | `enemy.life`, `enemy:getDamageRate()`, `enemy.shotHitCount`, `enemy.lifeDelta`; `enemy:hitPositions()` (in the order set) or `enemy:hitPositions(x, y)` (nearest first); `Enemy.allHitPositions(x, y)` |
| Texture size, frame timing | `GetTextureWidth`, `GetTextureHeight`, `GetLastFrameUpdateSpeed`, `GetLastFrameRenderSpeed` | `Texture.size(path)` (width, height), `System.lastUpdateMs()`, `System.lastRenderMs()` (milliseconds with fractions) |
| Float checks | `Float_IsNan`, `Float_IsInf`, `Float_GetSign`, `Float_CopySign`, `Float_Classify` | `Mathx.isNan`, `isInf`, `signOf`, `copySign(magnitude, sign)`, `classify` (a `Mathx.FloatType`) |
| Pattern shots | `ObjPatternShot_*` | `PatternShot.create()` and its methods and properties (`@std/patternshot`) |
| Movement | `ObjMove_SetPosition`, `_SetSpeed`, `_SetAngle`, `_SetDestAtFrame`, `_AddPatternA1..A5` | `obj.x`, `obj.y`, `obj.speed`, `obj.directionAngle`, `obj:moveTo(x, y, frames, lerp)`; for shots `_AddPatternA1..A5` is `motion:after(frames, Motion.linear{...})` / `Motion.change{...}` (aimed: `aim = true`; a later graphic change: set `shot.graphic` from a task) |
| Movement setters | `ObjMove_SetAcceleration`, `_SetMaxSpeed`, `_SetAngularVelocity`, `_SetAngularAcceleration`, `_SetAngularMaxVelocity`, `_SetSpeedX/Y/XY`, `_GetSpeedX/Y` | `obj.acceleration`, `obj.maxSpeed`, `obj.angularVelocity`, `obj.angularAcceleration`, `obj.angularMaxVelocity`, `obj.speedX`, `obj.speedY`, `obj:setSpeedXY(x, y)` (angles in degrees) |
| Movement patterns | `ObjMove_AddPatternB1..B3` (velocity along the axes), `C1..C4` (turned by an angle), `D1..D3` (to a point) | Gone. A queue of changes is a motion: `obj:move(Motion.linear{...}:after(frames, Motion.change{...}))` (B1's velocity as its speed and angle); going to a point later is `task.wait(frames)` then `obj:moveTo(x, y, frames, lerp)`, `moveToAtSpeed` or `moveToWeighted`; a turning axis velocity is `spin` on a `Motion.accel` |
| Movement control | `ObjMove_SetDestAtSpeed`, `_SetDestAtWeight`, `_SetProcessMovement`, `_GetProcessMovement`, `_GetMoveFrame`, `_GetMovementType`, `_CancelMovement` | `obj:moveToAtSpeed(x, y, speed)`, `obj:moveToWeighted(x, y, weight, maxSpeed)`, `obj.processMovement`; no move frame or movement type (keep your own counter; `obj:move` and `obj:moveTo` return how long they take); to stop: `obj:move(Motion.linear{ speed = 0 })` |
| Enemies | `ObjEnemy_Create`, `_SetLife`, `_AddIntersectionCircleA1` and `_SetIntersectionCircleToShot` (→ `enemy:collider{...}`), `_SetDamageRate`, `_SetMaximumDamage`, `_AddLifeEx`, `_SetDeleteFrame`, `GetAllEnemyID` | `Enemy.create(isBoss)`, `enemy.life`, `enemy:collider{...}`, `setDamageRate`, `enemy.maximumDamage`, `enemy:addLifeEx`, `enemy.deleteFrame`, `Enemy.all()` |
| Player scripts | `CreatePlayerShotA1`, `ObjPlayer_*`, `ObjSpell_*`, `SetPlayerSpeed`, `SetPlayerClip` | `Shot.createPlayerShot`, `Player.create()` and its methods, `SpellArea.create()`, `player:setSpeed`, `player:setClip` |
| Player state | `SetForbidPlayerShot`, `IsPermitPlayerShot`, `IsPlayerSpellActive`, `SetPlayerItemScope`, `SetPlayerInvincibleGraze`, `SetPlayerRebirthPosition`, `KillPlayer`, `GetPlayerSpeed`, `GetPlayerClip` ... | `player.forbidShot`, `player.canShoot`, `player.isSpellActive`, `player.itemScope`, `player.grazeWhileInvincible`, `player:setRebirthPosition`, `player:kill()`, `player:getSpeed()`, `player:getClip()` ... |
| Window, clock, frame rate | `GetScreenWidth`, `GetWindowedWidth`, `IsFullscreenMode`, `IsWindowFocused`, `GetCurrentUpdateFps`, `GetSystemTimeMilliS`, `GetCurrentDateTimeS`, `GetStageTimeF` | `System.renderSize()`, `windowSize()`, `isFullscreen()`, `isWindowFocused()`, `updateFps()`, `timeMilliseconds()`, `dateTime()` (`@std/system`), `Stage.currentFrame()` |
| Sprites and text | `ObjSprite2D_*`, `ObjPrim_*`, `ObjText_*`, `ObjMesh_*`, `ObjSpriteList2D_*` | `Objects.Sprite2D.new{...}` and properties (`sourceRect`, `destRect`, `position`, `alpha`, `blendMode`, `drawLayer`), `Objects.Primitive2D/3D`, `Text`, `Mesh`, `SpriteList2D`, `Sprite3D`, `ParticleList2D/3D`, `Trajectory3D` |
| Render object extras | `ObjRender_SetTextureFilterMin/Mag/Mip/SetTextureFilter`, `Obj_GetType`, `Obj_GetExistFrame`, `ObjPrim_GetVertexPosition/Color/Alpha`, `ObjPrim_SetVertexColorHSV`, `ObjSpriteList2D_SetAutoClearVertexCount`, `ObjText_SetTransCenter`, `ObjText_SetAutoTransCenter`, `ObjText_SetFontWeight`, `ObjText_GetTextLength`, `ObjText_GetTextLengthCU/CUL` | `obj:setTextureFilter(min, mag, mip)` / `obj.filterMin` ... (`Enums.TextureFilter`), `obj.objectType` (`Enums.ObjectType`), `obj.existFrame` (also on stage objects), `prim:getVertex(i)` / `getVertexPosition` / `getVertexColor` / `getVertexAlpha`, `prim:setVertexColorHsv`, `list.autoClearVertexCount`, `text.transCenter`, `text.autoTransCenter`, `text.fontWeight` (700 and up is bold: the engine's fonts have two faces), `text:getLength()`, `text:getLengthCU()`, `text:getLengthCUL()` |
| Render priority | `Obj_SetRenderPriority`, `Obj_SetRenderPriorityI`, `ObjRender_SetPermitCamera`, `SetShotRenderPriorityI`, `SetItemRenderPriorityI` | a named draw layer: `obj.drawLayer = "effects"`, your own with `Layers.define(name, { above = ..., camera = ... })`; `Stage.setShotDrawLayers` ([drawing order](luau.md#coordinates-and-drawing-order)) |
| Camera, fog | `SetCameraFocusX` ..., `SetFogParam` | `Camera.set(...)`, `Fog.set(...)` from `@std/camera` |
| Render to texture | `RenderToTextureA1`, `GetReservedRenderTargetName`, `SetInvalidRenderPriorityA1` | `RenderTexture.render(target, range)`, `RenderTexture.reserved`, `RenderTexture.setVisible(range, false)` / `showAll()` |
| Render targets, saving pictures | `CreateRenderTarget`, `CreateRenderTargetEx`, `ClearRenderTargetA1`-`A3`, `SaveSnapShotA1`-`A3`, `SaveRenderedTextureA1`-`A3` | `RenderTexture.create(name, width, height)` (freed by `Texture.unload`), `RenderTexture.clear(name, argb, rect)`, `System.saveSnapshot(path, rect, format)`, `Texture.save(name, path, rect, format)`, `Texture.encode(name, rect, format)` for the bytes. Rectangles are `{left, top, right, bottom}`; the format follows the extension (PNG, BMP or JPEG; `Enums.ImageFormat`). Files follow the `fs` rules: with the default `fileAccess` (sandbox) nothing can be written, and nothing is written while a replay plays. A render target holds what was drawn into it by the end of the last frame |
| Transition | `RenderSceneToTransitionTexture`, `GetTransitionRenderTargetName` | `Transition.fade()` / `Transition.capture()` and `Transition.TEXTURE` |
| Sound | `LoadSound`, `PlaySE`, `PlayBGM`, `StopSound`, `SetSoundDivisionVolumeRate` | `Sound.preload`, `Sound.playSe`, `Sound.playBgm`, `Sound.stop`, `Sound.setDivisionVolume` |
| Sound objects | `ObjSound_Create`, `_Load`, `_Play`, `_Stop`, `_SetVolumeRate`, `_SetPanRate`, `_SetLoopTime`, `_Seek`, `_GetInfo` ... | `Sound.create(path, division)` and its methods and properties (`play`, `stop`, `volume`, `pan`, `loop`, `setLoopTime`, `seek`, `length`, ...). Volume and pan are fractions (0 to 1, -1 to 1), not the old percentages. Not available: `ObjSound_GetSamplesFFT`, `SetResumeEnable` |
| Items | `CreateItemA1`, `CreateItemU1`, `CreateItemU2`, `CreateItemScore`, `LoadItemData`, `ObjItem_SetMoveToPlayer`, `ObjItem_SetRenderScoreEnable` | `Item.create`, `Item.createUser`, `Item.createScoreText`, `Item.loadData`, `item:moveToPlayer()`, `item.renderScore` (`@std/item`; `ITEM_*` are `Enums.ItemType`) |
| Item objects | `ObjItem_SetItemID`, `_SetDefinedMovePatternA1`, `_GetInfo`, `_SetAutoCollectEnableFlags`, `_SetIntersectionRadius`, `_SetIntersectionEnable`, `_GetIntersectionEnable`, `_SetMoveToPlayer`, `_IsMoveToPlayer`, `_Collect`, `_SetAutoDelete`, `_SetDefaultCollectMovement`, `_SetPositionRounding` | `item.imageId`, `item.moveType` (`Enums.ItemMoveType`), `item.autoCollect` (`Enums.ItemAutoCollect` added up), `item.hitRadius`, `item.intersectionEnable`, `item.movingToPlayer` (fires `Events.itemCollect` / `Events.itemCancel` like the original), `item:collect()`, `item.autoDelete`, `item.defaultCollectMovement`, `item.positionRounding` |
| Textures | `LoadTexture`, `LoadTextureInLoadThread`, `RemoveTexture` | `Texture.load`, `Texture.loadAsync` (and `Texture.pending()` to wait for it), `Texture.unload` |
| Input | `GetVirtualKeyState(VK_OK)` | an action: `Actions.pressed("ok")`, `Actions.down("shot")`, `Actions.state("bomb")` (`@std/actions`); `Input.virtualKeyState(...)` for a virtual key of your own (an `Enums.KeyState`) |
| Keyboard and mouse | `GetKeyState(KEY_*)`, `GetMouseState`, `GetMouseX`, `GetMouseY`, `GetMouseMoveZ`, `SetVirtualKeyState`, `GetVirtualKeyMapping`, `AddVirtualKey`, `AddReplayTargetVirtualKey`, `SetSkipModeKey` | `Input.keyState(Enums.Key.X)`, `mouseState(Enums.MouseButton.Left)`, `mouseX()` / `mouseY()` / `mousePosition()`, `mouseWheel()`, `setVirtualKeyState`, `virtualKeyMapping`, `addVirtualKey`, `addReplayTarget`, `setSkipKey` (`@std/input`). `Enums.Key` holds the USB HID scancodes (the key by its place, not by the layout), not the DirectInput `KEY_*` numbers. The mouse is in the picture's own coordinates (640x480 by default). Raw keys and the mouse are not recorded in replays; `addReplayTarget` records a virtual key you made up (up to 7, in the order added) |
| Window | `GetMonitorWidth`, `GetMonitorHeight`, `SetWindowTitle`, `GetConfigWindowTitle`, `SetEnableUnfocusedProcessing` | `System.monitorSize()`, `System.setWindowTitle(title)`, `System.configWindowTitle()`, `System.setUnfocusedProcessing(true)` (`@std/system`) |
| Replays | `SetStageReplayFile`, `SaveReplay`, `LoadReplayList` | `Replay.newStage()`, `Replay.newFile()`, `file:save(...)`, `Replay.list(...)`, `ReplayScenes.save/select` |
| Common data | `SetCommonData`, `GetCommonData`, `CreateCommonDataArea`, `SetAreaCommonData`, `GetAreaCommonData`, `DeleteCommonData`, `ClearCommonData`, `GetCommonDataValueKeyList`, `GetCommonDataAreaKeyList`, `IsCommonDataAreaExists`, `CopyCommonDataArea`, `DeleteWholeAreaCommonData`, `LoadCommonDataValuePointer`, `GetCommonDataPtr`, `SetCommonDataPtr`, `SaveCommonDataAreaA1/A2`, `LoadCommonDataAreaA1/A2`, `SaveCommonDataAreaToReplayFile`, `LoadCommonDataAreaFromReplayFile`, `SetReplayUserData`, `GetReplayUserData`, `IsReplayUserDataExists` | `CommonData.set/get/has/delete/clear/keys` (the default area), `CommonData.area(name)` and its `set/get/has/delete/clear/keys/ref`, `CommonData.exists/areaNames/copyArea/deleteArea`, `ref:get/set/isValid`, `area:save(path)` / `area:load(path)`, `area:saveToReplay()` / `area:loadFromReplay()`, `file:setUserData/getUserData/hasUserData` (`@std/commondata`, `@std/replayfiles`). Values are numbers, booleans, strings and lists of those, stored as copies. Without a path, `save`/`load` use `data/<CommonData.saveName>_common_<area>.dat` (set `saveName` once; the original used the script's name). `set` on an area that does not exist makes it (the original ignored the call). The data lives for one run, from the first script to the last, and files follow the `fileAccess` rules |
| Paths | `GetCurrentScriptDirectory`, `GetFileDirectory`, `GetFileName`, `GetFileNameWithoutExtension`, `GetFileExtension`, `GetFilePathList`, `GetDirectoryList`, `IsFileExists`, `IsDirectoryExists` | `script.directory()`, `Path.directory`, `Path.name`, `Path.stem`, `Path.extension`, `Path.listFiles`, `Path.listDirectories`, `Path.isFile`, `Path.isDirectory` (`@std/path`). Also `Path.join`, `Path.normalize`, `Path.relative`, `Path.withExtension`, `Path.isAbsolute`, and `Path.fromScript(p)` for a path relative to the running script. Directories end in `/` (`Path.directory("a/b.txt")` is `"a/"`), extensions keep their dot (`".txt"`). The listings and existence checks go through `fs` and follow its file access rules. Not available: `GetParentScriptDirectory`, `GetWorkingDirectory`, `GetModuleDirectory`, `GetModuleName`, `GetFileDirectoryFromModule`, `GetFileTopDirectory` (paths are relative to the game folder, which is `""`) |
| Files | `ObjFile_*` | `io.open`, `fs.*` ([file access](luau.md#files)) |
| Default effects | `TExplosionA` ... | `Effects.explosionA` |
| Angles, distances, rotation | `NormalizeAngle`, `AngularDistance`, `ReflectAngle`, `distance`, `dottheta`, `Rotate2D`, `Rotate3D`, `sincos`, `cbrt`, `nroot`, `erf`, `gamma` | `Mathx.normalizeAngle`, `angularDistance`, `reflectAngle`, `distance`, `angleBetween`, `rotate2D`, `rotate3D`, `sincos`, ... (`@std/mathx`; the `R` variants are `...Rad`) |
| Easing and interpolation | `Interpolate_Linear`, `_Smooth`, `_X`, `_Hermite`, `_X_Angle`, `_X_Array` ... | `Mathx.interpolate(a, b, x, lerpType)`, `interpolateHermite`, `interpolateAngle`, `interpolateArray` ...; vectors are Lua lists |
| Effect randomness | `prand`, `prand_int`, `psrand`, `count_rand` | `Mathx.prand`, `prandInt`, `prandSeed`; `Stage.randCount()` counts `Stage.rand` calls |
| Colour | `ColorARGBToHex`, `ColorHexToARGB`, `ColorRGBtoHSV`, `ColorHSVtoRGB` ... | `Color.argbToHex`, `hexToArgb`, `rgbToHsv`, `hsvToRgb`, `hsvToHex` (`@std/color`) |
| Matrices | `MatrixIdentity`, `MatrixMultiply`, `MatrixLookatLH`, `MatrixTransformVector` ... | `Matrix.identity`, `multiply`, `lookAtLH`, `transformVector` ... (`@std/matrix`, Direct3D layout as a list of 16) |
| Shape tests | `IsIntersected_Line_Circle`, `IsIntersected_Polygon_Polygon` ..., `GetObjectDistance`, `GetAngleToPlayer` | `Geometry.lineCircle`, `polygonPolygon` ..., `objectDistance`, `angleToPlayer` (`@std/geometry`, same arguments) |

## Constants

`DS_*` shot graphics are `DS.*` (`@std/ds`, same names without the prefix). `BLEND_*`, `PRIMITIVE_*`, `LERP_*`, `VK_*`, `KEY_*`, `STATE_*`, `OBJ_*`
and `EV_*` are in `@std/enums` (`Enums.BlendMode.AddRgb`, `Enums.VirtualKey.Ok`, `Enums.KeyState.Push`, `Enums.StageEvent.Graze`, ...).

## Not available, and what to do instead

| Old feature | What to do |
| --- | --- |
| Shot instance functions `ObjShot_*` beyond hit circles, damage, penetration, spell resist, erase, auto delete | Pick the `Shot.create*` variant that sets what you need; `PatternShot` for patterns with transforms |
| `ObjItem_Create`, `ObjItem_Regist`, `CreateItemA2`, `StartItemScript` | Make items with `Item.create` / `Item.createUser` (they are registered at once); the item events arrive as signals (`Events.itemGet`, ...) |
| Shader objects (`ObjShader_*`, HLSL) | The renderer is OpenGL, so the shader itself has to be rewritten: either in the engine's Godot-style shader language (`shader_type canvas_item;` with `fragment()` writing `COLOR`; see *The shader language* in `luau.md`), or in GLSL following the contract at the top of `source/DnhExecutor/Graphics/shaders/sprite2d.glsl`. Then `obj:setShader(path)` / `obj:resetShader()` work on render objects and on shots, items of an item data sheet, enemies and the player alike (not on built-in items, which are drawn together) (`ObjRender_SetShaderO`, `ObjShader_ResetShader`), and `Shader.load(path)` with `setFloat`, `setFloats`, `setTexture` sets its values (`ObjShader_SetFloat`, `_SetVector`, `_SetMatrix`, `_SetTexture`); values given that way belong to the file; for values of one object's own (several `ObjShader_Create` objects on one file) use a material: `Material.new(path)`, `material:set(name, value)`, `obj:setMaterial(material)` (`@std/material`). Not available: `ObjShader_SetTechnique` (GLSL has no techniques), `SetShaderI` / `ResetShaderI` (put a full-screen sprite above those render priorities whose shader reads the screen with `hint_screen_texture`, or draw them into a texture with `RenderTexture.render` and show it with a sprite that has the shader) |
| `SetWindowedDisplayMatrix`, `SetFullscreenDisplayMatrix`, `SetWindowedDisplayShader`, `SetFullscreenDisplayShader`, `GetConfigWindowSizeIndex` / `GetConfigWindowSizeList` | Not available: the picture is scaled to the window by the engine (`window.scaling` in `th_dnh.def`) |
| `ObjText_SetFontType`, `ObjText_SetFontCharacterSet`, `ObjRender_SetLighting*` (per-object lights), `ObjRender_SetFogEnable` per object, `ObjPrim_SetVertexIndex` | Not available; text uses the engine's font chain, light and fog are for the whole scene |
| `@Finalize`, `@Loading`, `@BackGround` | Clean up at the end of `mainLoop`; do loading in `initialize`; start a background task in `initialize` |
| `NotifyEvent` between scripts, `Obj_SetValue` | Call methods and use fields of the tables |
| `.mqo` meshes | Convert to glTF, fbx or obj |

## Pitfalls

- **Indexing.** Lua tables start at 1 and a `for` range includes both ends; `ascent(i in 0..n)` is `for i = 0, n - 1`.
- **Frames.** A task started with `task.spawn` first runs on the NEXT frame, as in the original; `task.wait(1)` is `yield()`.
- **Randomness.** `math.random` is removed on purpose; use `Stage.rand`, or a replay of your stage will not play back the same.
- **Degrees.** `math.sin` takes radians; `Deg.sin` takes degrees like the old `sin`.
- **Hit circles.** `ObjEnemy_AddIntersectionCircleA1` and the per-frame `ObjEnemy_SetIntersectionCircleToShot` / `ToPlayer` are
  gone: attach the shapes once with `enemy:collider{ hurtbox = ..., body = ..., both = ... }` and attach again to change them.
- **Handles.** A shot or enemy can be deleted by the engine at any time; test `obj.isDeleted` before using one you kept.
- **Loops that never yield** are stopped by the instruction budget with an error; every `while` needs a `yield()` or a `task.wait`.
