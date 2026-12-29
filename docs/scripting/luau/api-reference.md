# API reference (Luau)

<!-- Written by tools/gen_bindings.py from the typed stubs in luau/types/std - do not edit by hand; edit the stubs. -->

The standard library, `require("@std/<module>")`, as the editor sees it. The engine's own globals (`task`, `script`, `fs`, `io`,
`yield`, ...) are in [the Luau guide](guide.md); the shot graphics (`@std/ds`) are the `DS_*` names of `Default_ShotConst.txt` without
the prefix.

Contents: [actions](#actions), [assetload](#assetload), [bossscene](#bossscene), [bulletspec](#bulletspec), [camera](#camera), [collider](#collider), [color](#color), [commondata](#commondata), [deg](#deg), [ease](#ease), [effects](#effects), [enemy](#enemy), [enums](#enums), [events](#events), [flow](#flow), [geometry](#geometry), [icemountain](#icemountain), [input](#input), [item](#item), [layers](#layers), [material](#material), [mathx](#mathx), [matrix](#matrix), [motion](#motion), [objects](#objects), [path](#path), [patternshot](#patternshot), [pause](#pause), [player](#player), [playerparts](#playerparts), [program](#program), [rect](#rect), [rendertexture](#rendertexture), [replayfiles](#replayfiles), [replayscenes](#replayscenes), [rng](#rng), [scene](#scene), [script](#script), [shader](#shader), [shape](#shape), [shot](#shot), [signal](#signal), [sound](#sound), [spellarea](#spellarea), [stage](#stage), [stages](#stages), [stgobject](#stgobject), [stgsprite](#stgsprite), [style](#style), [system](#system), [textmenu](#textmenu), [texture](#texture), [transition](#transition), [tween](#tween), [types](#types)

## actions

`require("@std/actions")`

Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. A replay records the keys behind them,
so actions replay too.

local Actions = require("@std/actions")
if Actions.down("shot") then ... end        -- pressed this frame or held
if Actions.pressed("bomb") then ... end     -- pressed this frame

The menu keys (ok, cancel, pause and the four directions) are actions too. Input.virtualKeyState reads a virtual key itself.

### Functions

- `Actions.state(action: string): number` - The state of the key behind `action` this frame, as an Enums.KeyState (Free, Push, Hold, Pull).
- `Actions.down(action: string): boolean` - Pressed this frame, or held.
- `Actions.pressed(action: string): boolean` - Pressed this frame (not held from before).
- `Actions.held(action: string): boolean` - Held from an earlier frame (not pressed just now).
- `Actions.released(action: string): boolean` - Let go this frame.
- `Actions.free(action: string): boolean` - Not pressed, and not let go just now either.

## assetload

`require("@std/assetload")`

A file being loaded in the background: what Texture.loadAsync, Sound.preloadAsync and Objects.Mesh.preloadAsync return. It is a waitable (Flow.await gives
whether the file loaded), not a task: a race that drops it does not stop the load.

local boss = Texture.loadAsync(script.directory() .. "boss.png")
if not Flow.await(boss) then print("no picture: " .. boss.path) end
Flow.all(boss, bullets, music)

### Functions

- `AssetLoad.new(path: string, state: (path: string) -> number): AssetLoad` - For the libraries: a load of `path`, whose state `state(path)` asks the engine for.

### Type `AssetLoad`

| field | type | |
| --- | --- | --- |
| `path` | `string` | The path that was asked for. |
| `isDone` | `(self: AssetLoad) -> boolean` | True once the file is ready, or could not be loaded. |
| `succeeded` | `(self: AssetLoad) -> boolean` | True once the file is ready. False while it loads, if it does not exist or cannot be decoded, and if it was let go of (unload) before anything saw it ready. |
| `poll` | `(self: AssetLoad) -> (boolean, boolean?)` | What Flow.await and the others ask: done, then whether it loaded. |

## bossscene

`require("@std/bossscene")`

ObjEnemyBossScene and the boss steps it plays.

A BossStep is one step of a boss fight - what the old language called a Single script run inside the scene: a non-spell attack, a
spell card ... The scene asks it for its life, timer and spell data (plain fields), makes the boss Enemy objects for it, then runs
its initialize and mainLoop like any script, with tasks of their own. The step ends when its boss(es) are down and the script has
deleted them; the scene then moves on.

local BossStep = require("@std/bossscene").BossStep
local Attack = Class.define(BossStep)
Attack.life = 1500
Attack.timerSeconds = 60
function Attack:initialize() ... self.boss ... end

### Functions

- `BossStep.new(): BossStep`
- `BossStep.define(base: any, data: StepData): any` or `BossStep.define(data: StepData): any` - A step declared as data: a class built on `base` (BossStep when left out) with those values, and a new() that makes one. `local MidnightReverie = BossStep.define(ExRumiaStep, { title = "Midnight Reverie", life = 300, timer = 60, bonus = 30000 })`
- `BossScene.new(): BossScene`
- `BossScene.fight(steps: { BossStep }): { StepResult }` - Plays a boss fight of `steps`, one after the other, in the running task (as a scene: Scene.play(BossScene.fight, steps)), and returns how each step ended, in order.

### Type `BossStep`

What a step is: set these as fields of the step's class (or in new/initialize), and define initialize and mainLoop.

| field | type | |
| --- | --- | --- |
| `title` | `string?` | The spell card's name, for the HUD and the spell history (nil: none). |
| `life` | `number` | The life of the boss. |
| `lives` | `{ number }?` | The life of each boss when the step has several (one entry each); {life} when nil. |
| `timerSeconds` | `number` | Time limit in seconds (0 = none); when it runs out the boss life is set to 0. |
| `isSpell` | `boolean` |  |
| `spellScore` | `number` | The bonus for capturing the spell card. |
| `isLastSpell` | `boolean` |  |
| `isDurable` | `boolean` | A durable spell keeps its full bonus no matter how long it took. |
| `requireAllDown` | `boolean` | true: every boss must be down to end the step; false: one is enough. |
| `scriptDirectory` | `string?` | The folder script.directory() gives inside the step; the scene's own when nil. |
| `boss` | `Enemy.Enemy` | The first boss, made by the scene before initialize runs. |
| `startSpell` | `(self: BossStep) -> ()` | This step is now a spell card (the HUD announces it, the bonus rules apply). |
| `initialize` | `((self: BossStep) -> ())?` |  |
| `mainLoop` | `((self: BossStep) -> ())?` |  |
| `[string]` | `any` |  |

### Type `BossScene`

A boss fight: groups of steps played one after the other.

| field | type | |
| --- | --- | --- |
| `add` | `(self: BossScene, group: number, step: BossStep) -> ()` | Adds a step to group `group` (0-based). The steps of a group are played one after the other, then the next group. |
| `connect` | `(self: BossScene, event: string, fn: (...any) -> ()) -> ()` | fn is called when: "spellStarted" a spell card begins; "spellGained" one was captured (the argument is the bonus); "stepEnded" the active step ended and the next one is about to start. |
| `disconnect` | `(self: BossScene, event: string, fn: (...any) -> ()) -> ()` |  |
| `isActive` | `(self: BossScene) -> boolean` |  |
| `isSpell` | `(self: BossScene) -> boolean` |  |
| `setTimer` | `(self: BossScene, frames: number) -> ()` | Sets what is left of the active step's time, in frames (ObjEnemyBossScene_SetSpellTimer). |
| `run` | `(self: BossScene) -> ()` | Runs the whole fight; ends once every step has been played and all their tasks have finished. Run it as a task. |
| `[string]` | `any` |  |

### Type `StepData`

A step's values, by the names BossStep.define takes them under (`timer` is in seconds).

| field | type | |
| --- | --- | --- |
| `title` | `string?` |  |
| `life` | `number?` |  |
| `lives` | `{ number }?` |  |
| `timer` | `number?` |  |
| `spell` | `boolean?` |  |
| `bonus` | `number?` |  |
| `lastSpell` | `boolean?` |  |
| `durable` | `boolean?` |  |
| `requireAllDown` | `boolean?` |  |
| `directory` | `string?` |  |

### Type `StepResult`

How a step of a fight ended (BossScene.fight returns one per step).

| field | type | |
| --- | --- | --- |
| `step` | `BossStep` |  |
| `spell` | `boolean` | Was it a spell card? |
| `captured` | `boolean` | Was the spell card captured? |
| `bonus` | `number` | What capturing it added to the score (0 when not captured). |

## bulletspec

`require("@std/bulletspec")`

(internal) Turns a bullet description into the flat array the engine reads. Used by Shot.fire and obj:emit.

### Functions

- `BulletSpec.encode(spec: Spec, level: number?): ({ number }, number)` - The array, and how many bullets one fire makes.

### Type `Spec`

What Shot.fire and obj:emit take.

| field | type | |
| --- | --- | --- |
| `style` | `Style.Style \| number` | A Style or a graphic id. |
| `delay` | `number?` | Replaces the style's delay. |
| `shape` | `Shape.Shape?` | One bullet by default. |
| `motion` | `Motion.Motion?` |  |
| `owner` | `number?` | An Enums.ShotOwner (enemy by default). |
| `program` | `Program.Program?` | A bullet program that drives the bullets (in place of the motion's later changes). With one, `motion` may be left out: the bullets start at rest. |
| `uniforms` | `{ [string]: any }?` | The program's batch uniforms, by name: a number, a boolean, a Style or { x, y [, z] }. |
| `group` | `Program.Group?` | A group whose group uniforms the bullets read (a new one of their own by default). |

## camera

`require("@std/camera")`

The 3D camera that 3D objects of the world layer are seen through: it orbits a focus point at a radius. The stage puts it back to its defaults when it ends.

### Functions

- `Camera.set(focus: Types.Vec3, radius: number, elevationDegrees: number, azimuthDegrees: number)` - Sets everything at once: the focus {x, y, z}, the distance from it, and the two angles in degrees.
- `Camera.setFocus(value: Types.Vec3)` - SetCameraFocusX / Y / Z: the point the camera orbits.
- `Camera.setRadius(value: number)` - SetCameraRadius: the distance from the focus.
- `Camera.setElevationAngle(value: number)` - SetCameraElevationAngle: the angle above the ground plane, in degrees.
- `Camera.setAzimuthAngle(value: number)` - SetCameraAzimuthAngle: the angle around the vertical axis, in degrees.
- `Camera.getFocus(): Types.Vec3` - GetCameraFocusX / Y / Z: the point the camera orbits.
- `Camera.getRadius(): number` - GetCameraRadius: the distance from the focus.
- `Camera.getElevationAngle(): number` - GetCameraElevationAngle, in degrees.
- `Camera.getAzimuthAngle(): number` - GetCameraAzimuthAngle, in degrees.
- `Camera.setMode(mode: number)` - SetCameraMode: one of Camera.Mode.
- `Camera.setLookAt(point: Types.Vec3)` - SetCameraPosLookAt: the point a LookAt camera looks at.
- `Camera.setYaw(degrees: number)` - SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees): turn the camera on the spot, whatever its mode.
- `Camera.setPitch(degrees: number)` - SetCameraPitch, in degrees.
- `Camera.setRoll(degrees: number)` - SetCameraRoll, in degrees.
- `Camera.getYaw(): number` - GetCameraYaw, in degrees.
- `Camera.getPitch(): number` - GetCameraPitch, in degrees.
- `Camera.getRoll(): number` - GetCameraRoll, in degrees.
- `Camera.setPerspectiveClip(nearPlane: number, farPlane: number)` - SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).
- `Camera.getPosition(): Types.Vec3` - GetCameraX / GetCameraY / GetCameraZ: where the camera is now.
- `Camera.getViewMatrix(): { number }` - GetCameraViewMatrix / GetCameraProjectionMatrix / GetCameraViewProjectionMatrix: 16 numbers in the layout of @std/matrix (Direct3D's: left-handed, row by row, for row vectors), so they can go straight into its functions.
- `Camera.getProjectionMatrix(): { number }` - GetCameraProjectionMatrix, in the layout of @std/matrix.
- `Camera.getViewProjectionMatrix(): { number }` - GetCameraViewProjectionMatrix: the view matrix times the projection matrix.
- `Fog.set(start: number, finish: number, red: number, green: number, blue: number)` - SetFogParam: linear fog for 3D objects, from `start` to `finish` (distances from the camera), in the colour red, green, blue (0-255 each).
- `Fog.disable()` - SetFogEnable(false): no fog.
- `Camera2D.getFocus(): (number, number)` - Get2DCameraX / Get2DCameraY: the point it looks at.
- `Camera2D.getFocusX(): number` - Get2DCameraX
- `Camera2D.getFocusY(): number` - Get2DCameraY
- `Camera2D.getAngleZ(): number` - Get2DCameraAngleZ, in degrees.
- `Camera2D.getRatioX(): number` - Get2DCameraRatioX: the scale across.
- `Camera2D.getRatioY(): number` - Get2DCameraRatioY: the scale down.
- `Camera2D.getRatio(): number` - Get2DCameraRatio: the smaller of the two ratios.
- `Camera2D.setFocus(x: number, y: number)` - Set2DCameraFocusX and Set2DCameraFocusY at once.
- `Camera2D.setFocusX(x: number)` - Set2DCameraFocusX
- `Camera2D.setFocusY(y: number)` - Set2DCameraFocusY
- `Camera2D.setAngleZ(degrees: number)` - Set2DCameraAngleZ: degrees.
- `Camera2D.setRatio(ratio: number)` - Set2DCameraRatio: both ratios at once (2 shows the frame twice as big).
- `Camera2D.setRatioX(ratioX: number)` - Set2DCameraRatioX: the scale across.
- `Camera2D.setRatioY(ratioY: number)` - Set2DCameraRatioY: the scale down.
- `Camera2D.reset()` - Reset2DCamera: back in the middle, not turned, at ratio 1.
- `Camera2D.getMatrix(): { number }` - The matrix the camera makes now: 16 numbers in the layout of @std/matrix (a point of the frame times it is where it is drawn).

## collider

`require("@std/collider")`

Hit shapes to attach to an enemy or the player (enemy:collider{...}, player:collider{...}). Attached once, they follow the object as it moves (they do not turn with it): nothing has to be registered again every frame. Offsets are from the object's position.

### Functions

- `Collider.circle(radius: number, offsetX: number?, offsetY: number?): Shape` - A circle of `radius` at (offsetX, offsetY) from the object (0, 0 by default).
- `Collider.rect(width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?): Shape` - A rectangle centred at (offsetX, offsetY); `width` runs along `angle` (degrees); `cornerRadius` rounds its corners.
- `Collider.capsule(x1: number, y1: number, x2: number, y2: number, radius: number): Shape` - Everything within `radius` of the segment (x1, y1)-(x2, y2), in offsets from the object.
- `Collider.applyToEnemy(handle: number, spec: EnemySpec)` - Replaces the shapes attached to an enemy (scripts use enemy:collider).

### Type `Shape`

| field | type | |
| --- | --- | --- |
| `kind` | `string` |  |
| `x` | `number?` |  |
| `y` | `number?` |  |
| `radius` | `number?` |  |
| `width` | `number?` |  |
| `height` | `number?` |  |
| `angle` | `number?` |  |
| `cornerRadius` | `number?` |  |
| `x1` | `number?` |  |
| `y1` | `number?` |  |
| `x2` | `number?` |  |
| `y2` | `number?` |  |

### Type `EnemySpec`

An enemy's shapes: `hurtbox` meets the player's shots and spells, `body` the player, `both` either. Each is a shape or a list.

| field | type | |
| --- | --- | --- |
| `hurtbox` | `(Shape \| { Shape })?` |  |
| `body` | `(Shape \| { Shape })?` |  |
| `both` | `(Shape \| { Shape })?` |  |

### Type `PlayerSpec`

The player's hit circle (or circles) and how far beyond it a bullet grazes.

| field | type | |
| --- | --- | --- |
| `hitbox` | `Shape \| { Shape }` |  |
| `graze` | `number?` |  |

## color

`require("@std/color")`

Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed
form. A channel is a byte: a value outside 0-255 wraps round, as the original's cast to a byte does.

Also colour tables, as the C# Rgb and Rgba have them: named colours (Color.red ...), hex (Color.parse("#ff8000")), HSV 0 to 1
(Color.fromHsv), Color.lerp, Color.scale and Color.withAlpha.

### Functions

- `Color.argbToHex(a: number | { number }, r: number?, g: number?, b: number?): number` - ColorARGBToHex: the packed colour of four channels, or of a list {a, r, g, b} (missing channels are 255).
- `Color.hexToArgb(hex: number, control: number?): { number }` - ColorHexToARGB: the channels of a packed colour as the list {a, r, g, b}. `control` (optional) picks other channels and orders them: two bits for how many channels to give minus one (bits 8-9), then four two-bit channel numbers (0 = a, 1 = r, 2 = g, 3 = b), first channel in the top bits. The default, 0x31b, is the four channels in order.
- `Color.rgbToHsv(red: number, green: number, blue: number): Hsv` - ColorRGBtoHSV
- `Color.hexToHsv(hex: number): Hsv` - ColorHexRGBtoHSV: the same for a packed colour.
- `Color.hsvToRgb(hue: number, saturation: number, value: number): Types.Rgb` - ColorHSVtoRGB: hue in degrees (any number, it wraps), saturation and value 0-255.
- `Color.hsvToHex(hue: number, saturation: number, value: number): number` - ColorHSVtoHexRGB: the same as a packed colour with no alpha (0x00RRGGBB; argbToHex adds one).
- `Color.fromHex(hex: number): Types.Rgb` - A colour from a number written 0xRRGGBB: Color.fromHex(0xff8000) is orange.
- `Color.toHex(color: Types.Rgb): number` - The colour as a number 0xRRGGBB (an alpha is left out).
- `Color.rgbaFromHex(hex: number): Types.Rgba` - A colour with alpha from a number written 0xRRGGBBAA, as in CSS: Color.rgbaFromHex(0xff000080) is half-transparent red.
- `Color.rgbaToHex(color: Types.Rgb): number` - The colour as a number 0xRRGGBBAA (opaque if it has no alpha).
- `Color.parse(text: string): Types.Rgb` - A colour from text: "#RRGGBB" or the short "#RGB" ("#f80" is "#ff8800"); the '#' may be left out, the case does not matter. An error for anything else.
- `Color.tryParse(text: string?): Types.Rgb?` - Color.parse without the error: nil for what is not a colour.
- `Color.parseRgba(text: string): Types.Rgba` - A colour with alpha from text: "#RRGGBBAA", "#RRGGBB" (opaque), or the short "#RGBA" and "#RGB". An error for anything else.
- `Color.tryParseRgba(text: string?): Types.Rgba?` - Color.parseRgba without the error: nil for what is not a colour.
- `Color.fromHsv(hue: number, saturation: number, value: number): Types.Rgb` - A colour from its hue in degrees (0 red, 120 green, 240 blue; it wraps), its saturation and its value, both 0 to 1 (hsvToRgb takes them 0 to 255).
- `Color.lerp(a: Types.Rgb, b: Types.Rgb, t: number): Types.Rgb` - The colour `t` of the way from `a` to `b` (0 is a, 1 is b; held to 0 to 1). If either has an alpha, so does the result (none counts as opaque).
- `Color.scale(color: Types.Rgb, factor: number): Types.Rgb` - Each part times `factor`, held to 0 to 255 (an alpha is kept): Color.scale(Color.white, 0.5) is a mid grey.
- `Color.withAlpha(color: Types.Rgb, alpha: number): Types.Rgba` - The colour with an alpha (0 invisible, 255 opaque): a new table.
- `Color.withoutAlpha(color: Types.Rgb): Types.Rgb` - The colour without its alpha: a new table.
- `Color.format(color: Types.Rgb): string` - "#rrggbb", or "#rrggbbaa" for a colour with an alpha.

### Type `Hsv`

| field | type | |
| --- | --- | --- |
| `h` | `number` | 0-359, in degrees. |
| `s` | `number` | 0-255 |
| `v` | `number` | 0-255 |

## commondata

`require("@std/commondata")`

Common data: named values that outlive a script and are seen by every script of the run - a package hands the difficulty and the
score to its stages, a stage tells the next one what the player did (the old SetCommonData / GetAreaCommonData family).

local CommonData = require("@std/commondata")
CommonData.set("difficulty", 3)
local score = CommonData.area("score")
score:set("stage1", { 1200, 800 })

A value is a number, a boolean, a string or a list of values. What is stored is a copy. The data lives as long as a script of the run
does (it starts empty with every run).

### Functions

- `CommonData.area(name: string): Area` - The area `name` (made if it does not exist yet; CreateCommonDataArea).
- `CommonData.set(key: string, value: CommonValue)` - SetCommonData / GetCommonData / DeleteCommonData / ClearCommonData and the key list of the default area.
- `CommonData.get(key: string, default: CommonValue?): CommonValue?` - GetCommonData: the value of `key` in the default area, or `default` if it has none.
- `CommonData.has(key: string): boolean` - Whether the default area has a value under `key`.
- `CommonData.delete(key: string)` - DeleteCommonData: removes `key` from the default area.
- `CommonData.clear()` - ClearCommonData: empties the default area.
- `CommonData.keys(): { string }` - GetCommonDataValueKeyList: the keys of the default area, sorted.
- `CommonData.ref(key: string, default: CommonValue?): Ref` - LoadCommonDataValuePointer
- `CommonData.exists(name: string): boolean` - IsCommonDataAreaExists
- `CommonData.areaNames(): { string }` - GetCommonDataAreaKeyList: the names of the areas, in order.
- `CommonData.deleteArea(name: string)` - DeleteWholeAreaCommonData: the area and everything in it.
- `CommonData.copyArea(destination: string, source: string)` - CopyCommonDataArea: `destination` becomes a copy of `source` (made if need be).
- `CommonData.savePath(area: string): string` - The file an area is saved to when no path is given: data/<saveName>/<area>.dat.
- `CommonData.detached(bytes: string?): Area` - An area of its own, outside the run's data, with the contents `bytes` (what encode made; empty if nil or not that). A replay file keeps its user data like this.

### Type `CommonValue`

A value common data holds.

### Type `Ref`

LoadCommonDataValuePointer: a reference to one value, to read and write it later.

| field | type | |
| --- | --- | --- |
| `isValid` | `(self: Ref) -> boolean` | IsValidCommonDataValuePointer: the key is still there. |
| `get` | `(self: Ref, default: CommonValue?) -> CommonValue?` | GetCommonDataPtr: the value, or `default` when it is gone. |
| `set` | `(self: Ref, value: CommonValue) -> ()` | SetCommonDataPtr: writes the value (nothing happens if the key was deleted since). |

### Type `Area`

A named set of values (an area).

| field | type | |
| --- | --- | --- |
| `name` | `string` |  |
| `set` | `(self: Area, key: string, value: CommonValue) -> ()` | SetAreaCommonData. (An area that does not exist yet is made: the original ignored the call.) |
| `get` | `(self: Area, key: string, default: CommonValue?) -> CommonValue?` | GetAreaCommonData: the value, or `default` (nil if none) when the key is not there. |
| `has` | `(self: Area, key: string) -> boolean` |  |
| `delete` | `(self: Area, key: string) -> ()` | DeleteAreaCommonData: one key. |
| `clear` | `(self: Area) -> ()` | ClearAreaCommonData: every key (the area stays). |
| `keys` | `(self: Area) -> { string }` | GetCommonDataValueKeyList: the keys, in order. |
| `copyFrom` | `(self: Area, source: Area) -> ()` | CopyCommonDataArea: this area becomes a copy of `source`. |
| `ref` | `(self: Area, key: string, default: CommonValue?) -> Ref` | LoadCommonDataValuePointer / LoadAreaCommonDataValuePointer: given a `default`, a missing key is made with it (as the original did); without one, the reference of a missing key is not valid. |
| `encode` | `(self: Area) -> string` | The area as a string (the contents of a file): keys are in byte order, so the same data always gives the same bytes. |
| `decode` | `(self: Area, bytes: string) -> boolean` | Replaces the area with what `encode` made; false (and the area untouched) if the string is not that. |
| `save` | `(self: Area, path: string?) -> (boolean, string?)` | SaveCommonDataAreaA1 / A2: writes the area to a file (CommonData.savePath(name) if no path is given). Files are subject to the same rules as `fs`; true, or false and why. |
| `load` | `(self: Area, path: string?) -> (boolean, string?)` | LoadCommonDataAreaA1 / A2: replaces the area with the contents of a file; true, or false and why (the area is untouched). |
| `saveToReplay` | `(self: Area) -> boolean` | SaveCommonDataAreaToReplayFile: the area goes into the replay of this stage. Only while the stage is not a replay; true, or false if the stage records nothing. |
| `loadFromReplay` | `(self: Area) -> boolean` | LoadCommonDataAreaFromReplayFile: replaces the area with the one the replay kept; true, or false if it kept none of that name. Only while the stage is a replay. |

## deg

`require("@std/deg")`

The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths.

### Functions

- `Deg.sin(degrees: number): number` - sin of an angle in degrees.
- `Deg.cos(degrees: number): number` - cos of an angle in degrees.
- `Deg.tan(degrees: number): number` - tan of an angle in degrees.
- `Deg.atan2(y: number, x: number): number` - atan2: the heading of (x, y) from the origin, in degrees (y runs down, so 90 is straight down the screen).
- `Deg.asin(value: number): number` - asin, in degrees.
- `Deg.acos(value: number): number` - acos, in degrees.
- `Deg.toRadians(degrees: number): number` - ToRadians: degrees to radians (math.deg goes the other way).

## ease

`require("@std/ease")`

Easing curves: functions of a fraction t (0 at the start, 1 at the end) that bend it, so that a change speeds up, slows down,
overshoots or bounces. Tweens take one (@std/tween), and so does anything that blends by a fraction:

Tween.to(title, { alpha = 0 }, 30, { ease = Ease.outCubic })
local x = startX + (endX - startX) * Ease.inOutSine(frame / 60)

Every curve gives 0 at 0 and 1 at 1; back and elastic go past 0 and 1 on the way. `in` curves start slowly, `out` curves end
slowly, `inOut` do both. Any function of t is a curve too. Ease.fromLerp gives the curve of an Enums.LerpType (those of moveTo).

### Functions

- `Ease.linear(t: number): number` - No bending: the same speed all the way (LerpType.Linear).
- `Ease.smooth(t: number): number` - Speeds up, then slows down (LerpType.Smooth).
- `Ease.smoother(t: number): number` - Like smooth, gentler at both ends (LerpType.Smoother).
- `Ease.inQuad(t: number): number` - t squared: starts slow (LerpType.Accelerate).
- `Ease.outQuad(t: number): number` - Ends slow (LerpType.Decelerate).
- `Ease.inOutQuad(t: number): number` - Slow at both ends.
- `Ease.inCubic(t: number): number` - t cubed: starts slower than inQuad (LerpType.CubicIn).
- `Ease.outCubic(t: number): number` - Ends slower than outQuad (LerpType.CubicOut).
- `Ease.inOutCubic(t: number): number` - Slow at both ends, more than inOutQuad.
- `Ease.inQuart(t: number): number` - t to the fourth.
- `Ease.outQuart(t: number): number` - The quart curve turned around: ends very slow.
- `Ease.inOutQuart(t: number): number` - Quart at both ends.
- `Ease.inQuint(t: number): number` - t to the fifth.
- `Ease.outQuint(t: number): number` - The quint curve turned around.
- `Ease.inOutQuint(t: number): number` - Quint at both ends.
- `Ease.inSine(t: number): number` - A quarter of a cosine wave: starts gently (LerpType.SineIn).
- `Ease.outSine(t: number): number` - Ends gently (LerpType.SineOut).
- `Ease.inOutSine(t: number): number` - Gentle at both ends.
- `Ease.inExpo(t: number): number` - Almost still at first, then very fast.
- `Ease.outExpo(t: number): number` - Very fast, then almost still.
- `Ease.inOutExpo(t: number): number` - Almost still at both ends.
- `Ease.inCirc(t: number): number` - A quarter circle: starts slow, ends steep.
- `Ease.outCirc(t: number): number` - Starts steep, ends slow.
- `Ease.inOutCirc(t: number): number` - Circular at both ends.
- `Ease.inBack(t: number): number` - Pulls back a little before it goes (below 0 at first).
- `Ease.outBack(t: number): number` - Goes a little past the end, then settles back (above 1 near the end).
- `Ease.inOutBack(t: number): number` - Pulls back, then goes past and settles.
- `Ease.inElastic(t: number): number` - A spring wound up before it lets go (swings around 0).
- `Ease.outElastic(t: number): number` - A spring that overshoots and settles at the end (swings around 1).
- `Ease.inOutElastic(t: number): number` - Wound up, then overshooting.
- `Ease.inBounce(t: number): number` - Bounces before it leaves.
- `Ease.outBounce(t: number): number` - Drops and bounces to rest at the end.
- `Ease.inOutBounce(t: number): number` - Bounces at both ends.
- `Ease.fromLerp(lerpType: number): Easing` - The curve of an Enums.LerpType (the one moveTo uses); linear for a number that is none.
- `Ease.resolve(curve: (Easing | number)?): Easing` - A curve from what a script gave: a function as it is, an Enums.LerpType number by fromLerp, nil as linear. Errors otherwise.

### Type `Easing`

A curve: t from 0 to 1 in, the bent fraction out.

## effects

`require("@std/effects")`

The effects stage scripts commonly use (a port of script/default_system/Default_Effect.txt).

### Functions

- `Effects.explosionA(x: number, y: number, dAlpha: number, dScale: number)` - A white flash that grows and fades at (x, y). `dAlpha` is how much brightness is lost per frame (of 255), `dScale` how much it grows per frame. Run it as a task:  task.spawn(Effects.explosionA, x, y, 10, 0.6)

## enemy

`require("@std/enemy")`

An enemy, created and driven by the stage. It has no behaviour of its own beyond life, damage and collision: movement, attacks and what happens when it dies are up to the script. An enemy has no hitbox at all until enemy:collider{...} attaches one, and its life starts at 0 - set it after create().

### Functions

- `Enemy.fromHandle(handle: number): Enemy` - The enemy behind an object handle (one an event or a native call gave you).
- `Enemy.all(): { Enemy }` - GetAllEnemyID: every enemy on the stage.
- `Enemy.setDeleteClip(left: number, top: number, right: number, bottom: number)` - SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an enemy may go before it is deleted.
- `Enemy.create(isBoss: boolean?): Enemy` - `isBoss` only affects the object's type bookkeeping (ObjEnemyBoss vs ObjEnemy): it moves, collides and draws the same.
- `Enemy.allHitPositions(x: number?, y: number?): { { x: number, y: number } }` - GetAllEnemyIntersectionPosition: the centres of every enemy's hit areas (see hitPositions).

### Type `Enemy` (also everything in `StgSpriteObject.StgSpriteObject`)

| field | type | |
| --- | --- | --- |
| `life` | `number` |  |
| `lifeDelta` | `number` | ObjEnemy_GetInfo(INFO_DAMAGE_PREVIOUS_FRAME): the life the enemy lost in the previous frame (positive after damage, negative after healing; read-only). |
| `addLife` | `(self: Enemy, delta: number) -> ()` |  |
| `setDamageRate` | `(self: Enemy, shot: number, spell: number) -> ()` | Multipliers for the damage of player shots and of spells. (1, the default, is full damage, 0.1 a tenth; ph3 counted to 100) |
| `setAutoDelete` | `(self: Enemy, enabled: boolean) -> ()` |  |
| `deleteFrame` | `number` | ObjEnemy_SetDeleteFrame: the enemy is deleted after this many frames (write-only). |
| `maximumDamage` | `number` | ObjEnemy_SetMaximumDamage: the most life a frame can take from the enemy, whatever hits it (write-only). |
| `addLifeEx` | `(self: Enemy, delta: number) -> ()` | ObjEnemy_AddLifeEx: addLife, but a loss is held to maximumDamage for the frame. |
| `setDamageRateByShot` | `(self: Enemy, shotDataId: number, rate: number) -> ()` | ObjEnemy_SetDamageRateByShotDataID: the damage rate for the shots drawn with this shot-data id. |
| `positionFetching` | `boolean` | ObjEnemy_SetEnableIntersectionPositionFetching: whether the enemy's hit areas are found by Stage.nearestEnemyPosition (write-only). |
| `getDamageRate` | `(self: Enemy) -> (number, number)` | ObjEnemy_GetInfo(INFO_DAMAGE_RATE): the damage rates set with setDamageRate - the rate for shots, then for spells. |
| `shotHitCount` | `number` | ObjEnemy_GetInfo(INFO_SHOT_HIT_COUNT): how many player shots hit the enemy this frame (read-only). |
| `hitPositions` | `(self: Enemy, x: number?, y: number?) -> { { x: number, y: number } }` | GetEnemyIntersectionPositionByIdA1 / A2: the centres of this enemy's hit areas. Given a point, nearest to it first; without one, in the order they were set. Empty when positionFetching is false. |
| `collider` | `(self: Enemy, spec: Collider.EnemySpec) -> ()` | The enemy's hit shapes, attached once: they follow the enemy and replace every shape added before. `hurtbox`: where the player's shots hurt it; `body`: where touching it hurts the player; `both`: both. Each is a shape or a list of shapes. boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) } |
| `defeated` | `Types.Waitable` | Something to wait for (Flow.await, Flow.race): done once the life is down to 0, or the enemy is deleted (read-only). |

## enums

`require("@std/enums")`

The numbers the engine's interface uses, by name. They mirror the native enums, so a value here is a value there.

```lua
Enums = {
  BlendMode = { None = 0, Alpha = 1, AddRgb = 2, AddArgb = 3, Multiply = 4, Subtract = 5, Shadow = 6, InvDestRgb = 7, AlphaInv = 8 },
  CullMode = { None = 0, Clockwise = 1, CounterClockwise = 2 },
  TextBorderType = { None = 0, Full = 1, Shadow = 2 },
  -- One set of values for both alignments: Left/Right/Center horizontally, Top/Bottom/Center vertically
  TextAlignment = { Left = 0, Right = 1, Center = 2, Top = 3, Bottom = 4 },
  PrimitiveType = { LineList = 0, LineStrip = 1, TriangleList = 2, TriangleStrip = 3 },
  -- The easing of moveTo
  LerpType = { Linear = 0, Smooth = 1, Smoother = 2, Accelerate = 3, Decelerate = 4, CubicIn = 5, CubicOut = 6, SineIn = 7, SineOut = 8 },
  ShotOwner = { Player = 0, Enemy = 1, Both = 2 }, -- Both only for Shot.deleteInCircle
  ShotDeleteType = { All = 0, ShotOnly = 1, Child = 2 }, -- ShotOnly keeps lasers
  ShotDeleteEffect = { Immediate = 0, Fade = 1, ConvertToItem = 2 },
  -- The kinds of item (what the item events report; User items are the ones of an item data sheet)
  ItemType = { OneUp = -65536, OneUpSmall = -65535, Spell = -65534, SpellSmall = -65533, Power = -65532, PowerSmall = -65531, Point = -65530, PointSmall = -65529, ScoreText = -65528, Bonus = -65527, User = 0 },
  -- How an item moves (Item.moveType, ObjItem_SetDefinedMovePatternA1)
  ItemMoveType = { None = 0, ToPosition = 1, Down = 2, ToPlayer = 3, ScoreText = 4 },
  -- Which kinds of collection send an item to the player (Item.autoCollect); add them up
  ItemAutoCollect = { None = 0, CollectAll = 1, PlayerScope = 2, CollectionLine = 4, InCircle = 8, All = 15 },
  -- Why an item set off to the player (Events.itemCollect) or stopped (Events.itemCancel)
  ItemCollectType = { PlayerScope = 0, CollectionLine = 1, InCircle = 2, Single = 3, CollectAll = 4 },
  ItemCancelType = { PlayerDead = 0, Single = 1, CancelAll = 2 },
  -- The file formats a picture can be saved in (Texture.save, System.saveSnapshot)
  ImageFormat = { Png = 0, Bmp = 1, Jpg = 2 },
  -- The kind of an object (Obj_GetType)
  ObjectType = { Base = 0, Primitive2D = 1, Sprite2D = 2, SpriteList2D = 3, Primitive3D = 4, Sprite3D = 5, Trajectory3D = 6, ParticleList2D = 7, ParticleList3D = 8, Shader = 9, Mesh = 10, Text = 11, Sound = 12, FileText = 13, FileBinary = 14, Player = 128, SpellManage = 129, Spell = 130, Enemy = 131, EnemyBoss = 132, EnemyBossScene = 133, Shot = 134, LooseLaser = 135, StraightLaser = 136, CurveLaser = 137, ShotPattern = 138, Item = 139, Invalid = 255 },
  -- How a picture is sampled (setTextureFilter)
  TextureFilter = { None = 0, Point = 1, Linear = 2, Anisotropic = 3 },
  KeyState = { Free = 0, Push = 1, Pull = 2, Hold = 3 },
  VirtualKey = { Left = 0, Right = 1, Up = 2, Down = 3, Ok = 4, Cancel = 5, Shot = 6, Bomb = 7, SlowMove = 8, User1 = 9, User2 = 10, Pause = 11, FirstStageKey = 256, FirstPlayerKey = 512 },
  -- Keyboard keys for Input.keyState, Input.addVirtualKey and Input.setSkipKey: the USB HID scancodes (the key by its place on the
  -- keyboard, whatever the layout)
  Key = {
    A = 4, B = 5, C = 6, D = 7, E = 8, F = 9, G = 10, H = 11,
    I = 12, J = 13, K = 14, L = 15, M = 16, N = 17, O = 18, P = 19,
    Q = 20, R = 21, S = 22, T = 23, U = 24, V = 25, W = 26, X = 27,
    Y = 28, Z = 29, Num1 = 30, Num2 = 31, Num3 = 32, Num4 = 33, Num5 = 34, Num6 = 35,
    Num7 = 36, Num8 = 37, Num9 = 38, Num0 = 39, Return = 40, Escape = 41, Backspace = 42, Tab = 43,
    Space = 44, Minus = 45, Equals = 46, LeftBracket = 47, RightBracket = 48, Backslash = 49, Semicolon = 51, Apostrophe = 52,
    Grave = 53, Comma = 54, Period = 55, Slash = 56, CapsLock = 57, F1 = 58, F2 = 59, F3 = 60,
    F4 = 61, F5 = 62, F6 = 63, F7 = 64, F8 = 65, F9 = 66, F10 = 67, F11 = 68,
    F12 = 69, PrintScreen = 70, ScrollLock = 71, Pause = 72, Insert = 73, Home = 74, PageUp = 75, Delete = 76,
    End = 77, PageDown = 78, Right = 79, Left = 80, Down = 81, Up = 82, NumLock = 83, NumpadDivide = 84,
    NumpadMultiply = 85, NumpadMinus = 86, NumpadPlus = 87, NumpadEnter = 88, Numpad1 = 89, Numpad2 = 90, Numpad3 = 91, Numpad4 = 92,
    Numpad5 = 93, Numpad6 = 94, Numpad7 = 95, Numpad8 = 96, Numpad9 = 97, Numpad0 = 98, NumpadPeriod = 99, LeftCtrl = 224,
    LeftShift = 225, LeftAlt = 226, LeftGui = 227, RightCtrl = 228, RightShift = 229, RightAlt = 230, RightGui = 231,
  },
  -- The buttons of a gamepad for Input.addVirtualKey (South is the bottom button: A on an Xbox pad, Cross on a PlayStation one)
  GamepadButton = {
    South = 0, East = 1, West = 2, North = 3, Back = 4,
    Guide = 5, Start = 6, LeftStick = 7, RightStick = 8, LeftShoulder = 9,
    RightShoulder = 10, DpadUp = 11, DpadDown = 12, DpadLeft = 13, DpadRight = 14,
  },
  MouseButton = { Left = 0, Right = 1, Middle = 2, X1 = 3, X2 = 4 },
  PlayerState = { Normal = 0, Hit = 1, Down = 2, End = 3 },
  -- How a stage ended: still going, the script finished (or closed the stage) with the player alive, the player ran out of lives, or
  -- it was ended from outside (terminate)
  StageResult = { Running = 0, Cleared = 1, PlayerDown = 2, BrokenOff = 3 },
  -- What happened on the stage (the `kind` of an event the framework fires as a signal of @std/events)
  StageEvent = {
    ShotDeleteImmediate = 1, ShotDeleteFade = 2, ShotDeleteToItem = 3, PlayerShotDeleted = 4, Graze = 5, PlayerHit = 6,
    PlayerShootdown = 7, PlayerRebirth = 8, PlayerSpell = 9, ItemGet = 10, ItemCollect = 11, ItemCancel = 12,
  },
}
```

## events

`require("@std/events")`

The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported. Every connection is dropped when a stage starts, so listeners never outlive their stage.

### Functions

- `Events.reset()` - Called by the stage framework when a stage starts: drops every connection.

## flow

`require("@std/flow")`

Waiting for things, inside a task: a number of frames, another task, a signal, a condition, or the first or all of several.

Flow.await(boss:moveTo(cx, 60, 60))         -- a move is a number of frames
Flow.await(Events.playerHit)                 -- the next fire of a signal; returns its values
local which = Flow.race(task.spawn(attack), boss.defeated, 600)  -- the first to end; spawned losers are cancelled

What can be waited for: a number (frames), a Task (until it has ended), a Signal (its next fire), a signal's stream (each fire in turn), a function (until it returns a
true value) or a table with poll() (Types.Waitable). Each check happens once a frame, when the waiting task runs.

### Functions

- `Flow.await(waitable: any): ...any` - Waits until `waitable` is done; returns its values (a signal's fire, a poll's extra results).
- `Flow.waitUntil(condition: () -> boolean)` - Waits until a condition holds (checked now, then once a frame).
- `Flow.race(...: any): (number, ...any)` - Waits until the first of the waitables is done and returns its position (1 = the first), then its values. If two are done in the same check the one listed first wins. The others are dropped: tasks among them are cancelled, signals disconnected.
- `Flow.all(...: any)` - Waits until every waitable is done.

## geometry

`require("@std/geometry")`

Do two shapes overlap? The tests of the old language's IsIntersected_<shape>_<shape> functions, with the same arguments in the same order: a point is x, y; a circle x, y, radius; an ellipse x, y, radiusX, radiusY; a line x1, y1, x2, y2, width (a width of 1 or less is a plain segment); a regular polygon x, y, radius, sides, angle (degrees: where the first corner is); a polygon is a list of corners, each {x, y} or {x = x, y = y}. Plus the distances and headings between objects.

### Functions

- `Geometry.pointPolygon(px: number, py: number, polygon: { any }): boolean` - IsIntersected_Point_Polygon: is the point inside the polygon?
- `Geometry.pointCircle(px: number, py: number, cx: number, cy: number, radius: number): boolean` - IsIntersected_Point_Circle: is the point inside the circle?
- `Geometry.pointEllipse(px: number, py: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Point_Ellipse: is the point inside the ellipse?
- `Geometry.pointLine(px: number, py: number, x1: number, y1: number, x2: number, y2: number, width: number): boolean` - IsIntersected_Point_Line: is the point on the line of that width?
- `Geometry.pointRegularPolygon(px: number, py: number, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Point_RegularPolygon: is the point inside the regular polygon?
- `Geometry.circlePolygon(cx: number, cy: number, radius: number, polygon: { any }): boolean` - IsIntersected_Circle_Polygon: do the circle and the polygon overlap?
- `Geometry.circleCircle(x1: number, y1: number, r1: number, x2: number, y2: number, r2: number): boolean` - IsIntersected_Circle_Circle: do the two circles overlap?
- `Geometry.circleEllipse(cx: number, cy: number, radius: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Circle_Ellipse: do the circle and the ellipse overlap?
- `Geometry.circleRegularPolygon(cx: number, cy: number, radius: number, x: number, y: number, polygonRadius: number, sides: number, angle: number): boolean` - IsIntersected_Circle_RegularPolygon: do the circle and the regular polygon overlap?
- `Geometry.linePolygon(x1: number, y1: number, x2: number, y2: number, width: number, polygon: { any }): boolean` - IsIntersected_Line_Polygon: do the line and the polygon overlap?
- `Geometry.lineCircle(x1: number, y1: number, x2: number, y2: number, width: number, cx: number, cy: number, radius: number): boolean` - IsIntersected_Line_Circle: do the line and the circle overlap?
- `Geometry.lineEllipse(x1: number, y1: number, x2: number, y2: number, width: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Line_Ellipse: do the line and the ellipse overlap?
- `Geometry.lineLine(ax1: number, ay1: number, ax2: number, ay2: number, aWidth: number, bx1: number, by1: number, bx2: number, by2: number, bWidth: number): boolean` - IsIntersected_Line_Line: do the two lines overlap?
- `Geometry.lineRegularPolygon(x1: number, y1: number, x2: number, y2: number, width: number, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Line_RegularPolygon: do the line and the regular polygon overlap?
- `Geometry.polygonPolygon(a: { any }, b: { any }): boolean` - IsIntersected_Polygon_Polygon: do the two polygons overlap?
- `Geometry.polygonEllipse(polygon: { any }, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Polygon_Ellipse: do the polygon and the ellipse overlap?
- `Geometry.polygonRegularPolygon(polygon: { any }, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Polygon_RegularPolygon: do the polygon and the regular polygon overlap?
- `Geometry.objectDistance(a: any, b: any): number` - GetObjectDistance / GetObjectDistanceSq: between two objects (of the stage or drawn ones), in the plane.
- `Geometry.objectDistanceSq(a: any, b: any): number` - GetObjectDistanceSq: the square of objectDistance (cheaper, for comparing).
- `Geometry.objectDeltaAngle(from: any, to: any): number` - GetObjectDeltaAngle: the heading from the first object to the second, in degrees.
- `Geometry.angleToPlayer(object: any): number` - GetAngleToPlayer: the heading from an object to the player, in degrees.

## icemountain

`require("@std/icemountain")`

The default ice-mountain background of the stage framework. Scripts only need the draw layers it uses.

## input

`require("@std/input")`

The keyboard, the mouse and the virtual keys behind them (GetKeyState, GetMouseX ..., AddVirtualKey, SetSkipModeKey).

local Input = require("@std/input")
local Enums = require("@std/enums")
if Input.keyState(Enums.Key.Space) == Enums.KeyState.Push then ... end
local x, y = Input.mousePosition()

What the keyboard and the mouse say directly is NOT recorded in a replay: a stage that decides anything by it plays back differently.
Use the virtual keys for that.

### Functions

- `Input.keyState(key: number): number` - GetKeyState: a keyboard key (Enums.Key) as an Enums.KeyState (Free, Push, Pull, Hold).
- `Input.mouseState(button: number): number` - GetMouseState: a mouse button (Enums.MouseButton) as an Enums.KeyState.
- `Input.mouseX(): number` - GetMouseX / GetMouseY: where the mouse is in the picture the game draws (y down). Outside 0..width / 0..height over the bars round the picture or off the window.
- `Input.mouseY(): number` - GetMouseY: see mouseX.
- `Input.mousePosition(): (number, number)` - GetMouseX and GetMouseY at once.
- `Input.mouseWheel(): number` - GetMouseMoveZ: how far the wheel turned this frame.
- `Input.virtualKeyState(key: number): number` - GetVirtualKeyState: a virtual key (Enums.VirtualKey, or one added with addVirtualKey) as an Enums.KeyState. For the keys of the stage this is what a replay recorded, when one plays.
- `Input.setVirtualKeyState(key: number, state: number)` - SetVirtualKeyState: makes the key read as `state` (an Enums.KeyState) for the rest of this frame; the next frame it is what the keyboard says again. Not recorded.
- `Input.virtualKeyMapping(key: number): (number?, number?)` - GetVirtualKeyMapping: the keyboard key (Enums.Key) and gamepad button (Enums.GamepadButton) the virtual key is bound to; nil for whichever is not bound.
- `Input.addVirtualKey(key: number, keyboardKey: number?, gamepadButton: number?)` - AddVirtualKey: binds a virtual key to a keyboard key and a gamepad button (either may be nil). A key of your own is numbered from Enums.VirtualKey.FirstStageKey (a stage key) or FirstPlayerKey (a player key); an engine key is rebound. The binding lasts until the game is closed.
- `Input.addReplayTarget(key: number): boolean` - AddReplayTargetVirtualKey: the key is recorded in replays and played back from them. Up to 7 keys, in the order they are added (a script has to add the same keys in the same order every time). False if the key is recorded already or no place is left.
- `Input.setSkipKey(key: number?)` - SetSkipModeKey: the keyboard key that runs the game at the skip rate while it is held (Left Ctrl at the start; nil for none).

## item

`require("@std/item")`

Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. Like a shot, an item is created and driven by the stage; the script hears about it through the item events (Events.itemGet, itemCollect, itemCancel). The built-in kinds are Enums.ItemType; a User item shows a picture of an item data sheet (Item.loadData).

### Functions

- `Item.fromHandle(handle: number): Item` - The item behind an object handle (one an event or a native call gave you).
- `Item.loadData(path: string): boolean` - LoadItemData: loads an item data sheet (#UserItemData format); call it once before items refer to its ids. True if it loaded.
- `Item.create(itemType: number, x: number, y: number, score: number?): Item?` - CreateItemA1: a built-in item (an Enums.ItemType) at (x, y) worth `score` points, moving as items do by default. Nil if the item cap was reached or no stage is active.
- `Item.createUser(imageId: number, x: number, y: number, score: number?, destX: number?, destY: number?): Item?` - CreateItemU1 / CreateItemU2: an item that shows picture `imageId` of the item data sheet. With `destX` and `destY` it flies to that point.
- `Item.collectAll()` - CollectAllItems / CollectItemsInCircle / CancelCollectItems: send every item (or the ones inside a circle) to the player, or stop the ones on their way.
- `Item.collectInCircle(x: number, y: number, radius: number)` - CollectItemsInCircle: sends the items inside the circle to the player.
- `Item.cancelCollect()` - CancelCollectItems: the items on their way to the player stop and fall again.
- `Item.setDeleteClip(left: number, top: number, right: number, bottom: number)` - SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted.
- `Item.setTextureFilter(minFilter: number, magFilter: number)` - SetItemTextureFilter: how every item picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
- `Item.all(): { Item }` - GetAllItemID: every item on the stage.
- `Item.inCircle(x: number, y: number, radius: number, itemType: number?): { Item }` - GetItemIdInCircleA1 / A2: the items inside a circle, of one Enums.ItemType if `itemType` is given.
- `Item.createScoreText(score: number, x: number, y: number): Item?` - CreateItemScore: the number of points that floats up where an item was picked up.

### Type `Item` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `moveToPlayer` | `(self: Item) -> ()` | ObjItem_SetMoveToPlayer: the item flies to the player. |
| `renderScore` | `boolean` | ObjItem_SetRenderScoreEnable: whether the score floats up when the item is picked up (on by default; write-only). |
| `imageId` | `number` | ObjItem_SetItemID / GetInfo(INFO_ITEM_TYPE): the picture of the item data sheet a User item shows; on a built-in item, its Enums.ItemType. |
| `moveType` | `number` | ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, an Enums.ItemMoveType. |
| `autoCollect` | `number` | ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player, Enums.ItemAutoCollect values added up (All by default; write-only). |
| `hitRadius` | `number` | ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; write-only). |
| `intersectionEnable` | `boolean` | ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player picks the item up by touching it. |
| `movingToPlayer` | `boolean` | ObjItem_SetMoveToPlayer / IsMoveToPlayer: whether the item is on its way to the player. Setting it raises Events.itemCollect (true) or Events.itemCancel (false). |
| `collect` | `(self: Item) -> ()` | ObjItem_Collect: the player gets the item now, wherever it is. |
| `autoDelete` | `boolean` | ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (write-only). |
| `defaultCollectMovement` | `boolean` | ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (write-only). |
| `positionRounding` | `boolean` | ObjItem_SetPositionRounding: the item is drawn at whole pixels (write-only). |

## layers

`require("@std/layers")`

Named draw layers: where an object is drawn, by name. Each name says which space it is drawn in, whether the 2D camera moves it,
and where it sits among the other names of its space. Objects take a name (drawLayer); render-to-texture and hidden bands take
names too (@std/rendertexture).

Layers.define("bomb", { above = "bullets" })                  -- once, by the game (or the player script)
Layers.define("cutin", { below = "hud", camera = false })
local flash = Objects.Sprite2D.new { drawLayer = "bomb" }

Spaces, drawn in this order: "background" (behind the stage frame, screen pixels), "frame" (the stage frame, its own pixels; 3D
objects use the 3D camera, `camera` is about the 2D one) and "screen" (over everything, screen pixels). The engine's names, bottom
to top: backdrop, panel, panel.text (background); background .. background.top, player and magiccircle, enemies and items, bullets, effects,
effects.top (moved by the 2D camera), hud, hud.top (not moved) (frame); overlay, menu, menu.highlight, transition (screen).

### Functions

- `Layers.define(name: string, options: DefineOptions)` - Makes the draw layer `name` above or below an existing one. Defining it again the same way does nothing; another way is an error. The new layer is right next to the one given: of two put above the same one, the later is the lower.
- `Layers.has(name: string): boolean` - True if `name` has been made.
- `Layers.describe(name: string): (Space, boolean)` - The space of `name` and whether the 2D camera moves it; an error if there is no such name.
- `Layers.isBelow(a: string, b: string): boolean` - True if `a` is drawn under `b` (same space only). Names drawn together (enemies, items) are neither.

### Type `Space`

### Type `DefineOptions`

| field | type | |
| --- | --- | --- |
| `above` | `string?` | Put it just above this name (in its space)... |
| `below` | `string?` | ... or just below this one. |
| `space` | `Space?` | Must be the space of the name it is put next to, if given. |
| `camera` | `boolean?` | Frame only: whether the 2D camera moves it (by default, what the name it is put next to does). |

### Type `Range`

A name (that layer alone), or `from` .. `to` (either left out: the bottom or the top of the space), or all of a `space`.

### Type `DefaultNames`

The engine's own draw layer names (Layers.default), bottom to top in each space.

| field | type | |
| --- | --- | --- |
| `backdrop` | `"backdrop"` | "backdrop" (background space) |
| `panel` | `"panel"` | "panel" (background space) |
| `panelText` | `"panel.text"` | "panel.text" (background space) |
| `background` | `"background"` | "background" (frame space) |
| `backgroundTop` | `"background.top"` | "background.top" (frame space) |
| `player` | `"player"` | "player" (frame space) |
| `magicCircle` | `"magiccircle"` | "magiccircle" (frame space) |
| `enemies` | `"enemies"` | "enemies" (frame space) |
| `items` | `"items"` | "items" (frame space) |
| `bullets` | `"bullets"` | "bullets" (frame space) |
| `effects` | `"effects"` | "effects" (frame space) |
| `effectsTop` | `"effects.top"` | "effects.top" (frame space) |
| `hud` | `"hud"` | "hud" (frame space) |
| `hudTop` | `"hud.top"` | "hud.top" (frame space) |
| `overlay` | `"overlay"` | "overlay" (screen space) |
| `menu` | `"menu"` | "menu" (screen space) |
| `menuHighlight` | `"menu.highlight"` | "menu.highlight" (screen space) |
| `transition` | `"transition"` | "transition" (screen space) |

## material

`require("@std/material")`

Materials (Godot's ShaderMaterial): a shader with values of its own. Any number of materials can share one shader file, and each object
is drawn with the values of the material it was given - where a shader's own values (@std/shader) are seen by every object drawn with
that file. A value a material does not set is the shader file's, else the one the GLSL source initialises it with, else zero.

local glow = Material.new(script.directory() .. "Glow.glsl")
glow:set("strength", 0.8)
sprite:setMaterial(glow)
boss:setMaterial(glow:duplicate())

### Functions

- `Material.new(shader: string | { path: string }): (Material?, string?)` - A material drawing with `shader` (a path, "builtin:<name>", or a Shader). Nil and why if it cannot load.

### Type `Material`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `shaderPath` | `string` | The shader it draws with. |
| `set` | `(self: Material, name: string, value: (number \| boolean \| { number } \| string)?) -> ()` | Sets uniform `name`: a number, boolean, list of numbers (vector, mat3/mat4 column by column, array), or an image file / render target name for a sampler2D. nil sets it back to the default. A name the shader does not declare is ignored. |
| `setColor` | `(self: Material, name: string, argb: number, withAlpha: boolean?) -> ()` | A vec4 (a vec3 with `withAlpha` false) from a packed ARGB colour, as numbers from 0 to 1. |
| `get` | `(self: Material, name: string) -> (number \| { number })?` | What the uniform holds for this material: a number, or the list of its numbers; nil for a sampler or an undeclared name. |
| `duplicate` | `(self: Material) -> Material?` | A new material with the same shader and a copy of these values. |
| `release` | `(self: Material) -> ()` | Lets go of the material; objects drawn with it keep it. |

## mathx

`require("@std/mathx")`

The maths of the old script language that Luau's own math library does not have: angle helpers, distances, rotations, easing and interpolation, a few special functions and a random generator that replays do not depend on. Angles are in degrees (the old language's convention); the functions that also exist for radians have a `Rad` twin. A lerp type is an Enums.LerpType.

### Functions

- `Mathx.normalizeAngle(angle: number): number` - NormalizeAngle: the angle in [0, 360).
- `Mathx.normalizeAngleRad(angle: number): number` - NormalizeAngleR: the angle in [0, 2pi).
- `Mathx.angularDistance(from: number, to: number): number` - AngularDistance: how far to turn from `from` to `to` by the short way, in (-180, 180].
- `Mathx.angularDistanceRad(from: number, to: number): number` - AngularDistanceR: in (-pi, pi].
- `Mathx.reflectAngle(ray: number, surface: number): number` - ReflectAngle: the heading of a ray travelling at `ray` after it bounces off a surface lying along `surface`.
- `Mathx.reflectAngleRad(ray: number, surface: number): number` - ReflectAngleR: reflectAngle in radians.
- `Mathx.distance(x1: number, y1: number, x2: number, y2: number): number` - The distance between two points.
- `Mathx.distanceSq(x1: number, y1: number, x2: number, y2: number): number` - The square of the distance between two points (cheaper, for comparing).
- `Mathx.angleBetween(x1: number, y1: number, x2: number, y2: number): number` - dottheta / rdottheta: the heading from the first point to the second (y runs down, so 90 is straight down the screen).
- `Mathx.angleBetweenRad(x1: number, y1: number, x2: number, y2: number): number` - rdottheta: angleBetween in radians.
- `Mathx.rotate2D(x: number, y: number, angle: number, ox: number?, oy: number?): (number, number)` - Rotate2D: (x, y) turned by `angle` degrees about (ox, oy) (the origin by default). Returns the new x, y.
- `Mathx.rotate3D(x: number, y: number, z: number, angleX: number, angleY: number, angleZ: number, ox: number?, oy: number?, oz: number?): (number, number, number)` - Rotate3D: (x, y, z) turned about the x, y and z axes (degrees) about (ox, oy, oz). Returns the new x, y, z.
- `Mathx.direction(angle: number, length: number?): (number, number)` - The unit vector pointing at `angle` degrees, times `length` (1 by default): returns x, y. 0 is +x, 90 is +y (down the screen); quarter turns are exact (direction(90) is 0, 1). Mathx.angleBetween(0, 0, x, y) is the way back.
- `Mathx.directionRad(angle: number, length: number?): (number, number)` - direction for an angle in radians.
- `Mathx.sincos(angle: number): (number, number)` - sincos / rsincos: the sine and the cosine in one call.
- `Mathx.sincosRad(angle: number): (number, number)` - rsincos: sincos of an angle in radians.
- `Mathx.cbrt(x: number): number` - cbrt: the cube root, negative for a negative x.
- `Mathx.nroot(x: number, n: number): number` - nroot: the n-th root of x (1 when n is 0, as in the old language).
- `Mathx.erf(x: number): number` - The error function.
- `Mathx.gamma(x: number): number` - The gamma function (a factorial for whole numbers).
- `Mathx.ease(lerpType: number, x: number): number` - The fraction x (0..1) as a lerp type bends it (Linear if the type is unknown).
- `Mathx.interpolateModulate(a: number, b: number, c: number, x: number): number` - Interpolate_Modulate: linear with a wobble of strength c added.
- `Mathx.interpolateOvershoot(a: number, b: number, c: number, x: number): number` - Interpolate_Overshoot: linear with a single bulge of strength c in the middle.
- `Mathx.interpolateQuadraticBezier(a: number, b: number, c: number, x: number): number` - Interpolate_QuadraticBezier: from a to b, bent towards the control point c.
- `Mathx.interpolateCubicBezier(a: number, b: number, c1: number, c2: number, x: number): number` - Interpolate_CubicBezier: from a to b, bent towards the control points c1 and c2. (The original's formula is not a Bezier curve, so this is the standard one.)
- `Mathx.interpolateHermite(sx: number, sy: number, ex: number, ey: number, startLength: number, startAngle: number, endLength: number, endAngle: number, x: number): (number, number)` - Interpolate_Hermite: the point at x of the Hermite curve from (sx, sy) to (ex, ey) whose tangents have the given lengths and headings (degrees) at the two ends. Returns x, y.
- `Mathx.interpolatePacked(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_PackedInt: a and b are colours packed into 32 bits (4 bytes); each byte goes from a's to b's on its own.
- `Mathx.interpolateAngle(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_Angle / _AngleR: an angle (degrees / radians) to another by the short way, kept in [0, 360) / [0, 2pi).
- `Mathx.interpolateAngleRad(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_AngleR: interpolateAngle in radians.
- `Mathx.prand(min: number, max: number): number` - prand: a real number in [min, max] from a generator of its own that a replay does not record, for things that do not change the game (particles, background motion). Anything that does must use Stage.rand.
- `Mathx.prandInt(min: number, max: number): number` - prand_int: an integer in [min, max] from the same generator.
- `Mathx.prandSeed(seed: number)` - psrand: restarts that generator from `seed`.
- `Mathx.prandCount(): number` - count_prand / reset_count_prand: how many numbers prand and prandInt gave since the count was last reset.
- `Mathx.resetPrandCount()` - reset_count_prand: starts prandCount again from 0.
- `Mathx.isNan(x: number): boolean` - Float_IsNan
- `Mathx.isInf(x: number): boolean` - Float_IsInf: either infinity.
- `Mathx.signOf(x: number): number` - Float_GetSign: 1 or -1 by the sign bit (-0 gives -1).
- `Mathx.copySign(magnitude: number, sign: number): number` - Float_CopySign: `magnitude` with the sign of `sign` (C's copysign).
- `Mathx.classify(x: number): number` - Float_Classify: what kind of number x is, a Mathx.FloatType.

## matrix

`require("@std/matrix")`

4x4 matrices as the old language had them (Direct3D's): a list of 16 numbers, row by row, used with row vectors (v * M), so the translation is in the last row. Every function returns a new matrix and leaves its arguments alone.

### Functions

- `Matrix.identity(): Matrix4` - MatrixIdentity: the matrix that changes nothing.
- `Matrix.add(a: Matrix4, b: Matrix4): Matrix4` - MatrixAdd: a + b, element by element.
- `Matrix.subtract(a: Matrix4, b: Matrix4): Matrix4` - MatrixSubtract: a - b, element by element.
- `Matrix.multiply(a: Matrix4, b: Matrix4): Matrix4` - a * b: with row vectors this applies a first, then b.
- `Matrix.divide(a: Matrix4, b: Matrix4): Matrix4` - a / b: a times the inverse of b.
- `Matrix.transpose(m: Matrix4): Matrix4` - MatrixTranspose: rows become columns.
- `Matrix.determinant(m: Matrix4): number` - MatrixDeterminant
- `Matrix.inverse(m: Matrix4): Matrix4` - The inverse. A matrix with no inverse comes back unchanged, as the original's does.
- `Matrix.lookAtLH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4` - MatrixLookatLH / MatrixLookatRH: the view matrix of a camera at `eye` looking at `target` with `up` as its up, in a left- or right-handed coordinate system.
- `Matrix.lookAtRH(eye: Types.Vec3, target: Types.Vec3, up: Types.Vec3): Matrix4` - MatrixLookatRH: lookAtLH in a right-handed coordinate system.
- `Matrix.transformVector(v: Types.Vec3, m: Matrix4): { x: number, y: number, z: number, w: number }` - MatrixTransformVector: the vector (taken as x, y, z, 1) times the matrix.
- `Matrix.rotate(m: Matrix4, angleX: number, angleY: number, angleZ: number): Matrix4` - MatrixRotate: the matrix followed by a rotation of angleX, angleY and angleZ degrees (roll about z, then pitch about x, then yaw about y, like D3DXMatrixRotationYawPitchRoll).

### Type `Matrix4`

## motion

`require("@std/motion")`

How a bullet moves, as a value: built once, fired as often as you like (Shot.fire, obj:emit). It starts as `linear` or `accel` and may change later with `:after(frames, ...)`, counting from when the bullet is fired. Any number may be an Rng.range. Motion.accel{ speed = 5, angle = 90, accel = -0.08, max = 0 }:after(60, Motion.linear{ speed = 5, angle = 135 })

### Functions

- `Motion.linear(options: Options): Motion` - Straight on at `speed` toward `angle` (degrees, 0 = right, clockwise).
- `Motion.accel(options: Options): Motion` - Speeding up by `accel` a frame until `max`, turning by `spin` degrees a frame. Without a `max`, a bullet that slows down stops at 0 and one that speeds up has no cap.
- `Motion.change(options: Options): Motion` - For :after only: changes just what is given, leaving the rest as it is.
- `Motion.isMotion(value: any): boolean` - Whether `value` is a motion (made by this module).

### Type `Num`

### Type `Options`

| field | type | |
| --- | --- | --- |
| `speed` | `Num?` |  |
| `angle` | `Num?` |  |
| `accel` | `Num?` |  |
| `max` | `Num?` |  |
| `spin` | `Num?` |  |
| `aim` | `boolean?` | A start: the angle is from the line to the player. A change: relative to the player as it starts. |

### Type `Motion`

| field | type | |
| --- | --- | --- |
| `after` | `(self: Motion, frames: number, motion: Motion) -> Motion` | A copy that changes to `motion` `frames` frames after the bullet is fired. A `linear` there zeroes what it does not set (the old ObjMove_AddPatternA1); `accel` sets all five numbers; `change` only what it gives (ObjMove_AddPatternA2..A5). |

## objects

`require("@std/objects")`

Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). Every class has a creator that takes an
optional table of properties to start with:

local sprite = Objects.Sprite2D.new { drawLayer = "effects", blendMode = BlendMode.AddRgb }
sprite:setTexture("script/foo/foo.png")
sprite.sourceRect = Types.rectFromLTRB(1, 1, 63, 63)
sprite.position = Types.vec2(x, y)

### Functions

- `Objects.Sprite2D.new(options: ObjectOptions?): Sprite2D`
- `Objects.Primitive2D.new(options: ObjectOptions?): Primitive2D`
- `Objects.Primitive3D.new(options: ObjectOptions?): Primitive3D`
- `Objects.Mesh.new(options: ObjectOptions?): Mesh`
- `Objects.Mesh.preload(path: string): boolean` - Loads a model now and keeps it until it is unloaded, so that the mesh that loads it later does not stall a frame; true if it loaded.
- `Objects.Mesh.preloadAsync(path: string): AssetLoad.AssetLoad` - The same on a worker thread, so the game keeps running meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the model loaded.
- `Objects.Mesh.unload(path: string)` - Lets go of a model kept by preload, preloadAsync or load. The meshes that show it stay as they are.
- `Objects.SpriteList2D.new(options: ObjectOptions?): SpriteList2D`
- `Objects.Sprite3D.new(options: ObjectOptions?): Sprite3D`
- `Objects.Trajectory3D.new(options: ObjectOptions?): Trajectory3D`
- `Objects.ParticleList2D.new(options: ObjectOptions?): ParticleList2D`
- `Objects.ParticleList3D.new(options: ObjectOptions?): ParticleList3D`
- `Objects.Text.new(options: ObjectOptions?): Text`
- `Objects.Text.loadFont(path: string, alias: string?): boolean` - Loads a .ttf/.otf/.ttc font file (including from archives) and registers it under its path, its OpenType family names, and optional alias. Returns true if it loaded.

### Type `DanmakufuObject`

| field | type | |
| --- | --- | --- |
| `handle` | `number` | The engine's number for the object. |
| `angleX` | `number` | Rotation about the X axis, in degrees. Default 0. |
| `angleY` | `number` | Rotation about the Y axis, in degrees. Default 0. |
| `angleZ` | `number` | Rotation about the Z axis, in degrees: for a 2D object, its turn on screen (clockwise). Default 0. |
| `angle` | `Types.Vec3` | All three axes at once, in degrees. Default 0, 0, 0. |
| `color` | `Types.Rgb` | The colour the picture is multiplied by. Default white (255, 255, 255), which leaves it as it is. |
| `alpha` | `number` | 0 (invisible) to 255 (opaque). Default 255. |
| `blendMode` | `number` | An Enums.BlendMode. Default Alpha. |
| `visible` | `boolean` | Whether it is drawn. Default true. |
| `relativeObject` | `DanmakufuObject?` | Composes this object's position, angle and scale under another object's world transform each frame. nil detaches. Default nil. |
| `setShader` | `(self: DanmakufuObject, path: string) -> ()` | Loads and assigns a custom shader program by file path. |
| `resetShader` | `(self: DanmakufuObject) -> ()` |  |
| `setMaterial` | `(self: DanmakufuObject, material: { handle: number }) -> boolean` | Draws the object with a material (@std/material): its shader with the material's values. True if it took it; resetShader takes it off. |
| `delete` | `(self: DanmakufuObject) -> ()` |  |
| `isDeleted` | `boolean` | True once the object was deleted (by delete, or at the end of the stage). |
| `deleted` | `Types.Waitable` | Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only). |
| `spawn` | `<T...>(self: DanmakufuObject, f: (T...) -> (), T...) -> Types.Task` | A task that belongs to the object: f(...) runs like task.spawn's and ends at the wait it is in once the object is deleted, as do the tasks it spawns. |
| `ownTask` | `(self: DanmakufuObject) -> ()` | The running task belongs to the object from here on: it ends at its next wait once the object is deleted. If the object is already gone the task ends here. |
| `objectType` | `number` | Obj_GetType: an Enums.ObjectType (read-only). |
| `existFrame` | `number` | Obj_GetExistFrame: the frames the object has lived (read-only). |
| `drawLayer` | `string?` | Where the object is drawn: a named draw layer (@std/layers), e.g. "effects". Default nil: drawn with the bullets. |
| `drawOrder` | `number` | The object's place among the others on its draw layer: a higher number is in front. Default 0. Equal ones are drawn in the order they were made, unless moved. Bullets, items, enemies and the player are drawn just in front of the 0s of their layer. |
| `bringToFront` | `(self: DanmakufuObject) -> ()` | In front of every other object on its layer (it takes the highest drawOrder there). Done once: what is made or moved later can go in front of it again. |
| `sendToBack` | `(self: DanmakufuObject) -> ()` | Behind every other object on its layer (it takes the lowest drawOrder there). Done once. |
| `bringInFrontOf` | `(self: DanmakufuObject, target: DanmakufuObject) -> ()` | Just in front of `target`, another render object, joining its layer and its drawOrder. Done once: it does not follow the target afterwards. |
| `sendBehind` | `(self: DanmakufuObject, target: DanmakufuObject) -> ()` | Just behind `target`, another render object, joining its layer and its drawOrder. Done once. |

### Type `Placed2D`

A drawn object that shows a picture: all but Mesh (its textures come from its model file) and Text (it draws its letters). Where an object drawn in 2D is and its size (Sprite2D, SpriteList2D, Primitive2D, Text, ParticleList2D). It is drawn flat, so it has no depth: a z given anyway is left out.

| field | type | |
| --- | --- | --- |
| `position` | `Types.Vec2` | Where it is drawn, in pixels of its layer (frame pixels in the stage frame). Default 0, 0. |
| `scale` | `Types.Vec2` | The size factor across and down. Default 1, 1. |

### Type `Placed3D`

Where an object in the 3D scene is and its size (Sprite3D, Primitive3D, Mesh, Trajectory3D, ParticleList3D).

| field | type | |
| --- | --- | --- |
| `position` | `Types.Vec3` | Where it is, in world units. Default 0, 0, 0. |
| `scale` | `Types.Vec3` | The size factor along each axis. Default 1, 1, 1. |

### Type `TexturedObject` (also everything in `DanmakufuObject`)

| field | type | |
| --- | --- | --- |
| `setTexture` | `(self: TexturedObject, path: string) -> ()` | ObjPrim_SetTexture: the picture file the object draws (loaded now if it was not loaded before), or a render target ("__" names). |
| `filterMin` | `number` | ObjRender_SetTextureFilterMin: how the picture is sampled when it is shrunk, an Enums.TextureFilter. Default Linear. Write-only. |
| `filterMag` | `number` | ObjRender_SetTextureFilterMag: the same when it is enlarged. Default Linear. Write-only. |
| `filterMip` | `number` | ObjRender_SetTextureFilterMip: the same between its mip levels. Default None (no mipmaps), until filterMin or filterMag is set: that makes it Linear too unless it was set itself. Write-only. |
| `setTextureFilter` | `(self: TexturedObject, minFilter: number, magFilter: number?, mipFilter: number?) -> ()` | ObjRender_SetTextureFilter: all three at once (the magnifying and mip filters follow the shrinking one by default). |

### Type `DepthSettings`

The depth settings of the objects drawn in 3D (Sprite3D, Primitive3D, ParticleList3D, Trajectory3D, Mesh); 2D objects are drawn without depth.

| field | type | |
| --- | --- | --- |
| `zWrite` | `boolean` | Whether the object writes its depth, so that 3D objects drawn later hide behind it. Default true for a Mesh, false for the others. |
| `zTest` | `boolean` | Whether the object is hidden behind 3D objects drawn before it that wrote their depth. Default true for Mesh, Sprite3D, Primitive3D and ParticleList3D, false for a Trajectory3D. |
| `cullingMode` | `number` | Which sides of the object's triangles are not drawn, an Enums.CullMode. Default None. |

### Type `QuadObject` (also everything in `TexturedObject`)

A textured object drawn as quads, each showing a rectangle of its picture: sprites, sprite lists (the next quad) and particle lists (every particle's quad).

| field | type | |
| --- | --- | --- |
| `sourceRect` | `Types.Rect` | The part of the texture shown, in pixels; fractions are kept (an edge between two pixels shows a blend of both). |
| `destRect` | `Types.Rect` | Where it is drawn relative to the object's position. |
| `setDestCenter` | `(self: QuadObject) -> ()` | ObjSprite2D_SetDestCenter: draws the picture centred on the object's position, at the size of sourceRect (set that first, if it is not the whole texture). On a Sprite2D and a SpriteList2D it follows the source rectangle from then on; on the others it is worked out once, now. |
| `setSourceDestRect` | `(self: QuadObject, rect: Types.Rect) -> ()` | ObjSprite3D_SetSourceDestRect: shows the part `rect` of the texture centred on the object's position, at its size (sourceRect, then setDestCenter). |

### Type `ObjectOptions`

What the creators take: any property of the object being made. What is left out keeps its default (see DanmakufuObject and the object's own type).

| field | type | |
| --- | --- | --- |
| `position` | `(Types.Vec2 \| Types.Vec3)?` | {x, y} for a 2D object, {x, y, z} for a 3D one. |
| `angleX` | `number?` |  |
| `angleY` | `number?` |  |
| `angleZ` | `number?` |  |
| `angle` | `Types.Vec3?` |  |
| `scale` | `(Types.Vec2 \| Types.Vec3)?` | {x, y} for a 2D object, {x, y, z} for a 3D one. |
| `color` | `Types.Rgb?` |  |
| `alpha` | `number?` |  |
| `blendMode` | `number?` |  |
| `zWrite` | `boolean?` | (only on the objects drawn in 3D) |
| `zTest` | `boolean?` |  |
| `cullingMode` | `number?` |  |
| `drawLayer` | `string?` |  |
| `drawOrder` | `number?` |  |
| `visible` | `boolean?` |  |
| `relativeObject` | `DanmakufuObject?` |  |
| `sourceRect` | `Types.Rect?` |  |
| `destRect` | `Types.Rect?` |  |
| `[string]` | `any` |  |

### Type `Sprite2D` (also everything in `QuadObject`)

A textured quad.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `Types.Rect` | The part of the texture shown, in pixels. Default the whole texture. |
| `destRect` | `Types.Rect` | Where it is drawn relative to the object's position. Default as large as sourceRect, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture. |

### Type `VertexArray<T>`

One part of every vertex of a primitive as a list, counted from 1 (positions, uvs, colors, normals): a view of the engine's vertices, as long as vertexCount. arr[i] reads or writes one; set, get and fill many in one engine call; `for i, v in arr` goes through a copy.

| field | type | |
| --- | --- | --- |
| `set` | `(self: VertexArray<T>, values: { T }, first: number?) -> ()` | Sets the part of the vertices from `first` (1 by default) on to `values`, in one engine call. |
| `get` | `(self: VertexArray<T>, first: number?, count: number?) -> { T }` | The part of `count` vertices from `first` (default: 1, and every one left), as a new list. |
| `fill` | `(self: VertexArray<T>, value: T) -> ()` | Sets the part of every vertex to `value`. |

### Type `PrimitiveVertex`

A vertex as prim[i] reads it; writing prim[i] sets the parts the table has.

### Type `PrimitiveIndices`

The order a primitive's vertices are drawn in, as vertex numbers from 1. Unset, they are drawn as numbered; #indices is how many are drawn.

| field | type | |
| --- | --- | --- |
| `set` | `(self: PrimitiveIndices, list: { number }) -> ()` | Draws the vertices in this order (an empty list is reset()); an index that is not a vertex is an error. |
| `reset` | `(self: PrimitiveIndices) -> ()` | Back to drawing the vertices as they are numbered. |
| `get` | `(self: PrimitiveIndices) -> { number }` | The indices drawn, as a new list. |

### Type `Primitive` (also everything in `TexturedObject`)

A mesh whose vertices a script edits (2D or 3D). prim[i] is vertex i counted from 1 (the setVertex* methods count from 0).

| field | type | |
| --- | --- | --- |
| `positions` | `VertexArray<Types.Vec3>` | The vertices' positions, relative to the object's position. |
| `uvs` | `VertexArray<Types.Uv>` | The vertices' texture coordinates as 0..1 fractions (setVertexUVT takes pixels). |
| `colors` | `VertexArray<Types.Rgba>` | The vertices' colours with alpha. |
| `indices` | `PrimitiveIndices` | The order the vertices are drawn in: indices:set({ 1, 2, 3, 3, 2, 4 }) is a square of two triangles. |
| `primitiveType` | `number` | An Enums.PrimitiveType. Default TriangleList. |
| `vertexCount` | `number` | How many vertices there are; set it before the vertices. Default 0, at most 65536. New vertices are at 0, 0, 0, white and opaque. |
| `setVertexPosition` | `(self: Primitive, index: number, x: number, y: number, z: number) -> ()` |  |
| `setVertexUV` | `(self: Primitive, index: number, u: number, v: number) -> ()` | Texture coordinates as 0..1 fractions of the texture. |
| `setVertexUVT` | `(self: Primitive, index: number, u: number, v: number) -> ()` | Texture coordinates in pixels of the current texture (set the texture first). |
| `setVertexColor` | `(self: Primitive, index: number, r: number, g: number, b: number) -> ()` |  |
| `setVertexAlpha` | `(self: Primitive, index: number, alpha: number) -> ()` |  |
| `getVertex` | `(self: Primitive, index: number) -> { position: Types.Vec3, color: Types.Rgb, alpha: number }?` | ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: the vertex, or nil if there is no such vertex (indices start at 0, like the setters'). |
| `getVertexPosition` | `(self: Primitive, index: number) -> Types.Vec3?` |  |
| `getVertexColor` | `(self: Primitive, index: number) -> Types.Rgb?` |  |
| `getVertexAlpha` | `(self: Primitive, index: number) -> number?` |  |
| `setVertexColorHsv` | `(self: Primitive, index: number, hue: number, saturation: number, value: number) -> ()` | ObjPrim_SetVertexColorHSV: hue in degrees, saturation and value 0-255 (see @std/color). |

### Type `Primitive2D` (also everything in `Primitive`)

A primitive in the 3D world. A primitive drawn in 2D.

### Type `Primitive3D` (also everything in `Primitive`)

| field | type | |
| --- | --- | --- |
| `normals` | `VertexArray<Types.Vec3>` | The vertices' normals, for lighting: {0, 0, 1} at first. |

### Type `Mesh` (also everything in `DanmakufuObject`)

A static 3D model.

| field | type | |
| --- | --- | --- |
| `coordinate2D` | `boolean` | The model is placed like a sprite (pixels of its layer, y running down) instead of in the 3D world (write-only). Default false. |
| `load` | `(self: Mesh, path: string) -> boolean` | Loads the model (glTF 2 or .glb, .fbx, .obj); true if it loaded. Its textures come from the model file itself. |

### Type `SpriteList2D` (also everything in `QuadObject`)

A batch of sprites sharing one texture and one draw call. Set position, angleZ, scale and colour, then addVertex() to bake the current transform into the next quad; repeat; call clearVertexCount() each frame before baking them again.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `Types.Rect` | The part of the texture the next quad shows, in pixels. Default the whole texture: call setTexture before addVertex. |
| `destRect` | `Types.Rect` | Where the next quad is drawn relative to the object's position. Default as large as sourceRect, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture. |
| `addVertex` | `(self: SpriteList2D) -> ()` | Bakes the object's current position, angle, scale, colour and alpha as the next quad of the batch. Setting them afterwards does not change the quads already added. |
| `clearVertexCount` | `(self: SpriteList2D) -> ()` | Drops every baked quad. |
| `autoClearVertexCount` | `boolean` | ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in (write-only). Default false. |
| `closeVertex` | `(self: SpriteList2D) -> ()` | Marks the batch closed and resets position, angle and scale to identity. |

### Type `Sprite3D` (also everything in `QuadObject`)

A textured quad in the 3D world.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `Types.Rect` | The part of the texture shown, in pixels. Default the whole texture. |
| `destRect` | `Types.Rect` | The quad's corners in the object's own space. Default as large as sourceRect (0, 0, width, height), one world unit for each pixel; 0, 0, 1, 1 without a texture. |
| `billboard` | `boolean` | When on, the quad always faces the camera whatever the object's own angle is. Default false. |

### Type `Trajectory3D` (also everything in `TexturedObject`)

The path of a moving point, drawn as a ribbon: every frame it records where the object is (position) and draws a ribbon through the recorded points, oldest to newest. A texture can be put on it (setTexture).

| field | type | |
| --- | --- | --- |
| `setInitialLine` | `(self: Trajectory3D, first: Types.Vec3, second: Types.Vec3) -> ()` | ObjTrajectory3D_SetInitialPoint: the two points the ribbon starts from, before the object has moved. |
| `pointCount` | `number` | How many points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived (read-only). |
| `alphaVariation` | `number` | ObjTrajectory3D_SetAlphaVariation: 0 keeps the ribbon equally opaque all along; 1 fades its tail out completely. Default 0. |
| `complementCount` | `number` | ObjTrajectory3D_SetComplementCount: how many smoothing segments are put between each two recorded points. Default 0: straight lines. |

### Type `ParticleList` (also everything in `QuadObject`)

One quad drawn many times in one call. Describe the quad once (sourceRect and destRect), then every frame addInstance for each particle: the list forgets them at the end of the frame.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `Types.Rect` | The part of the texture each particle shows, in pixels. Default empty (0, 0, 0, 0). Reads nil until set. |
| `destRect` | `Types.Rect` | Each particle's quad around its position. Default empty (0, 0, 0, 0): nothing is seen until it is set. Reads nil until set. |
| `clearInstance` | `(self: ParticleList) -> ()` | Drops every instance added so far this frame. |
| `addInstance` | `(` | Adds one particle: a position, a scale (default 1) and an angle in degrees (default 0), optionally a colour (default white) with an alpha (default 255) and three free numbers `extra` that a custom shader (setShader) can read. |
| `self` | `ParticleList` |  |
| `position` | `Types.Vec3` |  |
| `scale` | `Types.Vec3?` |  |
| `angle` | `Types.Vec3?` |  |
| `color` | `Types.Rgb?` |  |
| `alpha` | `number?` |  |
| `extra` | `Types.Vec3?` |  |

### Type `ParticleList2D` (also everything in `ParticleList`)

A particle list drawn in 2D.

### Type `ParticleList3D` (also everything in `ParticleList`)

A particle list in the 3D world.

### Type `Text` (also everything in `DanmakufuObject`)

Laid-out text (one sprite per glyph, so it has no setTexture).

| field | type | |
| --- | --- | --- |
| `content` | `string` | The string shown (markup of the engine's text syntax is read unless syntacticAnalysis is off). Default "". |
| `fontFamily` | `string` | The font family name, custom font alias, or loaded font path (ObjText_SetFontType). Empty = engine default. |
| `trySetFontFamily` | `(self: Text, family: string) -> boolean` | Switches fontFamily; returns false (leaving the font unchanged) if no loaded or installed font matches. |
| `fontSize` | `number` | The height of the letters, in pixels. Default 20. |
| `fontBold` | `boolean` | Default false. |
| `fontItalic` | `boolean` | Default false. |
| `fontUnderline` | `boolean` | Default false. |
| `fontColorTop` | `Types.Rgb` | The colour at the top of each letter; it shades into fontColorBottom downwards. Default white (255, 255, 255). |
| `fontColorBottom` | `Types.Rgb` | The colour at the bottom of each letter. Default white (255, 255, 255). |
| `fontBorderWidth` | `number` | How thick the outline is, in pixels. Default 0: an outline needs this and fontBorderType. |
| `fontBorderType` | `number` | The outline around the letters, an Enums.TextBorderType. Default None. |
| `fontBorderColor` | `Types.Rgb` | The colour of the outline. Default white (255, 255, 255). |
| `maxWidth` | `number` | The width, in pixels, at which a line wraps. Default 0: no limit. |
| `maxHeight` | `number` | The height, in pixels, past which lines are not drawn. Default 0: no limit. |
| `linePitch` | `number` | Extra space between lines, in pixels. Default 4. |
| `sidePitch` | `number` | Extra space between letters, in pixels. Default 0. |
| `fixedWidth` | `number` | Fixed horizontal advance per glyph, in pixels (0 = use each glyph's natural advance). Default 0. |
| `horizontalAlignment` | `number` | An Enums.TextAlignment (Left, Right or Center), within maxWidth. Default Left. |
| `verticalAlignment` | `number` | An Enums.TextAlignment (Top, Bottom or Center), within maxHeight. Default Top. |
| `syntacticAnalysis` | `boolean` | Whether the markup in the text is read; false shows it as written. Default true. |
| `vertexColor` | `{ r: number, g: number, b: number, a: number }` | A colour and alpha every letter is multiplied by, on top of the font colours. Default white and opaque (255, 255, 255, 255). |
| `transCenter` | `{ x: number, y: number }` | ObjText_SetTransCenter: the point the text turns and scales about, {x, y} in the text's own pixels, when autoTransCenter is off. Default 0, 0. |
| `autoTransCenter` | `boolean` | ObjText_SetAutoTransCenter: turn and scale about the middle of the text instead. Default true. |
| `fontWeight` | `number` | ObjText_SetFontWeight: 0-1000. The engine's fonts have a regular and a bold face: 700 and above is bold (write-only). |
| `getLength` | `(self: Text) -> number` | ObjText_GetTextLength: how many characters the text has, a full-width one counting for two (half-width kana and ASCII count for one). |
| `getLengthCU` | `(self: Text) -> number` | ObjText_GetTextLengthCU: how many glyphs the laid-out text has in all. |
| `getLengthCUL` | `(self: Text) -> { number }` | ObjText_GetTextLengthCUL: how many glyphs each line of the laid-out text has. |
| `totalWidth` | `number` | Measured by the engine after layout (read-only). |
| `totalHeight` | `number` |  |

## path

`require("@std/path")`

Paths as strings: joining, taking apart, tidying, and finding what is in a folder (GetFileDirectory, GetFileName,
GetFileNameWithoutExtension, GetFileExtension, GetFilePathList, GetDirectoryList, IsFileExists, IsDirectoryExists ...).

local Path = require("@std/path")
Path.join("script/MyGame", "img", "boss.png")   --> "script/MyGame/img/boss.png"
Path.directory("script/a/b.txt")                --> "script/a/"
Path.stem("script/a/b.txt")                     --> "b"
Path.normalize("script/a/../b/./c.png")         --> "script/b/c.png"

Only text is handled, except by isFile, isDirectory, listFiles and listDirectories, which go through `fs` and follow its file access
rules. Both "/" and "\" separate; what is made uses "/". The game folder itself is "" (as script.directory() says).

### Functions

- `Path.isAbsolute(path: string): boolean` - "/x", "\x" and "C:/x" are absolute; "C:x" is not.
- `Path.join(...: string): string` - Joins the parts with "/". An absolute part starts over; empty parts are left out. Nothing else is tidied (see normalize).
- `Path.directory(path: string): string` - GetFileDirectory: everything up to and including the last separator ("" if there is none).
- `Path.name(path: string): string` - GetFileName: what follows the last separator ("" for a path that ends in one).
- `Path.stem(path: string): string` - GetFileNameWithoutExtension
- `Path.extension(path: string): string` - GetFileExtension: with its dot (".png"); "" if there is none (".hidden" has none).
- `Path.withExtension(path: string, extension: string?): string` - The path with its extension replaced (with or without the dot); nil or "" takes the extension off.
- `Path.normalize(path: string): string` - Tidies a path: "\" becomes "/", repeated separators and "." names go, ".." cancels the name before it (it stays in a relative path with nothing to cancel, and is dropped at a root). A trailing "/" is kept. The game folder comes out as "".
- `Path.relative(path: string, base: string): string?` - The way from folder `base` to `path` ("../img/a.png"); "" if they are the same place; nil if there is none (one is absolute and the other not, or they are on different drives).
- `Path.fromScript(path: string): string` - A path given relative to the running script's folder, as a path relative to the game folder (GetCurrentScriptDirectory + path).
- `Path.isFile(path: string): boolean` - IsFileExists (false for what `fs` does not let the script see).
- `Path.isDirectory(path: string): boolean` - IsDirectoryExists
- `Path.listFiles(directory: string): ({ string }?, string?)` - GetFilePathList: the files in a folder (not the folders), as paths that start with `directory`, in name order. nil and a reason if it cannot be listed.
- `Path.listDirectories(directory: string): ({ string }?, string?)` - GetDirectoryList: the same for the folders in it.

## patternshot

`require("@std/patternshot")`

A pattern shot generator (the old ObjPatternShot): configure the pattern once, then fire it as often as you like. All angles are
degrees. Delete it when the script no longer needs it.

local ring = PatternShot.create()
ring.parent = boss
ring.pattern = PatternShot.Pattern.Ring
ring.graphic = DS.BALL_S_RED
ring:setSpeed(2, 1)
ring:setShotCount(22, 1)
ring:fire()

### Functions

- `PatternShot.create(owner: number?): PatternShot` - A generator that fires enemy shots (or `owner`'s: an Enums.ShotOwner). (It is nil when no stage is running, which a script inside a stage never sees: typed as present.)

### Type `PatternShot`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `isDeleted` | `boolean` | Whether the generator no longer exists (read-only). |
| `parent` | `StgObject.StgObject` | The object whose position the base point follows (while the base point is BASE_POINT_RESET, the default) (write-only). |
| `pattern` | `number` | A PatternShot.Pattern (write-only). |
| `kind` | `number` | A PatternShot.Kind (write-only). |
| `initialBlend` | `number` | Blend mode (an Enums.BlendMode) of the shots while they are still in their delay (write-only). |
| `graphic` | `number` | The shot graphic: a DS.* id or one from your own shot sheet (write-only). |
| `delay` | `number` |  |
| `shootRadius` | `number` | Shots start this far from the base point along their own direction (write-only). |
| `clone` | `(self: PatternShot) -> PatternShot` | An independent copy with the same settings (and transforms). |
| `delete` | `(self: PatternShot) -> ()` |  |
| `setShotCount` | `(self: PatternShot, way: number, stack: number) -> ()` | How many shots per row ("way") and how many rows ("stack"). |
| `setSpeed` | `(self: PatternShot, baseSpeed: number, argument: number) -> ()` | Base speed and the pattern's speed argument (the stack's spread). |
| `setAngle` | `(self: PatternShot, baseAngle: number, argument: number) -> ()` | Base angle and the pattern's angle argument (spacing/spread). |
| `setBasePoint` | `(self: PatternShot, x: number, y: number) -> ()` |  |
| `setBasePointOffset` | `(self: PatternShot, x: number, y: number) -> ()` |  |
| `setBasePointOffsetCircle` | `(self: PatternShot, angle: number, radius: number) -> ()` | Offsets the base point by `radius` in direction `angle` (degrees). |
| `setLaserParameter` | `(self: PatternShot, width: number, length: number) -> ()` | Lasers only: width and length. |
| `addTransform` | `(self: PatternShot, transformType: number, ...number) -> ()` | Appends a transform (a PatternShot.Transform); the parameters depend on its type. |
| `setTransform` | `(self: PatternShot, slot: number, transformType: number, ...number) -> ()` | Replaces (or creates) the transform in slot `slot`. |
| `fire` | `(self: PatternShot) -> { Shot.Shot }` | Fires the pattern; returns the shots it created. |

## pause

`require("@std/pause")`

The engine's pause screen: the stage area dims and a menu offers to carry on, stop the stage, or start again. Call it from a task of
the package, with the stage held:

run:setPaused(true)
local choice = Pause.run()
run:setPaused(false)

### Functions

- `Pause.run(): "resume" | "end" | "retry"` - Returns when the player has chosen: "resume", "end" or "retry".

## player

`require("@std/player")`

The stage's one player object, created and driven by the stage: it moves with the arrow keys and slow-move key by itself. Firing and bombing are left to the script: poll @std/actions for shot and bomb and make shots yourself.

### Functions

- `Player.create(): Player` - Creates the stage's player object. There is only one meaningful player per stage.
- `Player.current(): Player` - The stage's player object. (It is nil while none has been made, which a script running inside a stage never sees: typed as present so that `Player.current().x` checks.)

### Type `Player` (also everything in `StgSpriteObject.StgSpriteObject`)

| field | type | |
| --- | --- | --- |
| `life` | `number` |  |
| `spell` | `number` |  |
| `power` | `number` |  |
| `state` | `number` | An Enums.PlayerState (read-only). |
| `deathbombLoss` | `number` | Frames of the deathbomb window lost for every hit (write-only). |
| `deathbombFrames` | `number` | The length of the deathbomb window after a hit, in frames (write-only). |
| `itemCollectLine` | `number` | Items fly to the player while it is at this height or above; -10000 turns it off. |
| `invincibilityFrame` | `number` | Frames of invincibility left (read-only). |
| `setClip` | `(self: Player, left: number, top: number, right: number, bottom: number) -> ()` | The rectangle (frame coordinates) the player stays inside. |
| `setSpeed` | `(self: Player, fast: number, slow: number) -> ()` | How fast the player walks, and how fast while the slow key is held. |
| `setInvincibilityFrame` | `(self: Player, frames: number) -> ()` |  |
| `getSpeed` | `(self: Player) -> (number, number)` | GetPlayerSpeed: how fast the player walks, and how fast with the slow key held. |
| `getClip` | `(self: Player) -> (number, number, number, number)` | GetPlayerClip: the rectangle the player stays inside. Returns left, top, right, bottom. |
| `forbidShot` | `boolean` | SetForbidPlayerShot / SetForbidPlayerSpell: the player cannot shoot / bomb while true (write-only). |
| `forbidSpell` | `boolean` |  |
| `canShoot` | `boolean` | IsPermitPlayerShot / IsPermitPlayerSpell: whether the player may shoot / bomb right now (read-only). |
| `canBomb` | `boolean` |  |
| `isWaitingLastSpell` | `boolean` | IsPlayerLastSpellWait: the player has been hit and a bomb may still save them (read-only). |
| `callBomb` | `(self: Player) -> boolean` | Calls a bomb as if the bomb key had been pressed: uses up one from the stock and starts the spell (the PlayerSpell event). False when it cannot be called now: bombing is forbidden, the player is not in play, a bomb is already active, or there is none left. |
| `isSpellActive` | `boolean` | IsPlayerSpellActive: a bomb is going on (read-only). |
| `itemScope` | `number` | SetPlayerItemScope: the radius within which the player picks items up (write-only). |
| `grazeWhileInvincible` | `boolean` | SetPlayerInvincibleGraze: whether the player still grazes while invincible (write-only). |
| `eraseShotsOnHit` | `boolean` | SetPlayerIntersectionEraseShot: whether a hit clears the shot that did it (write-only). |
| `stateEndEnabled` | `boolean` | SetPlayerStateEndEnable: whether the player may reach the End state when out of lives (write-only). |
| `shootdownEvent` | `boolean` | SetPlayerShootdownEventEnable: whether a hit sends the shoot-down event (write-only). |
| `downStateFrame` | `number` | SetPlayerDownStateFrame: the frames the player stays down after a hit (write-only). |
| `setRebirthPosition` | `(self: Player, x: number, y: number) -> ()` | SetPlayerRebirthPosition: where the player comes back after a hit. |
| `kill` | `(self: Player) -> ()` | KillPlayer: the player is hit (by nothing in particular). |
| `endSpell` | `(self: Player) -> ()` | The bomb is over; the next one may start. |
| `collider` | `(self: Player, spec: Collider.PlayerSpec) -> ()` | The hit circle (or circles) and the graze ring around it, attached once; they replace the ones there were. player:collider{ hitbox = Collider.circle(1), graze = 20 } |

## playerparts

`require("@std/playerparts")`

The parts a player script is configured from, instead of hand-written state machines: the burst shot controller and the movement
speeds; bombs are scenes (@std/scene). RumiaPlayer uses all of them.

local Parts = require("@std/playerparts")
local shot = Parts.burst {
period = 5, length = 30, offsetY = -16,
unfocused = { { speed = 15, angle = 270, damage = 1.7, penetration = 3, graphic = 1 }, ... },
focused = { ... },
}
task.spawn(shot.run, shot, player)            -- fires for as long as the task runs

### Functions

- `Parts.burst(options: BurstOptions): Burst` - A burst shot controller. Pressing shot starts a burst of `length` frames firing a volley every `period` frames; a tap still fires a whole burst, and holding shot through a burst starts the next one right after it.
- `Parts.movement(player: Player.Player, options: { speed: number, focused: number? })` - Sets the player's speeds in px/frame: normal and focused (the normal one if left out).

### Type `VolleyShot`

One player shot of a volley: speed in px/frame, angle in degrees.

### Type `BurstOptions`

| field | type | |
| --- | --- | --- |
| `period` | `number` | Frames between volleys (a volley on the burst's first frame, then every `period`). |
| `length` | `number` | Frames a burst lasts. |
| `offsetX` | `number?` | Where the shots start, relative to the player. |
| `offsetY` | `number?` |  |
| `unfocused` | `{ VolleyShot }?` | The volley fired while focus is not held, and the one while it is (the unfocused one if left out). |
| `focused` | `{ VolleyShot }?` |  |
| `onFocusedBurst` | `(() -> ())?` | Called every frame of a burst while focused. |
| `onUnfocused` | `(() -> ())?` | Called every frame the controller works while not focused. |

### Type `Burst`

| field | type | |
| --- | --- | --- |
| `period` | `number` |  |
| `length` | `number` |  |
| `frame` | `number` | Frames into the burst (-1: not firing). |
| `queued` | `boolean` | Another burst starts when this one ends (shot held through it). |
| `step` | `(self: Burst, player: Player.Player) -> ()` | One frame of the controller: nothing while the player is not in its normal state. |
| `isFiring` | `(self: Burst) -> boolean` | True while a burst is on. |
| `run` | `(self: Burst, player: Player.Player) -> ()` | Works every frame, forever: run it as a task. |

## program

`require("@std/program")`

Bullet programs: small programs in their own language that run natively on every bullet they drive. Load one, then fire bullets with it (Shot.fire's program, uniforms and group). local Wave = Program.load("program/wave.bullet") Shot.fire(x, y, { style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 24 }, program = Wave, uniforms = { amplitude = 40 } })

### Functions

- `Program.load(path: string): Program` - A program file, loaded once; loading it again gives the same program. Errors (with the compile errors in the log) if it does not compile.
- `Program.source(text: string): Program` - A program from its text.
- `Program.isProgram(value: any): boolean` - Whether `value` is a program (made by load or source).
- `Program.motionPreset(): Program` - The built-in program the Motion presets compile to (every bullet fired without a program runs it): no hooks, and the motion's :after changes are kept.
- `Program.defineStyle(name: string, style: Style.Style | number)` - A style name programs may use (the DS names are defined already).
- `Program.bulletCount(): number` - How many programmed bullets are alive.
- `Program.droppedEmits(): number` - How many emits the emit limit or the shot cap dropped this stage.
- `Program.group(): Group` - A new group for this stage.

### Type `DriveOptions`

| field | type | |
| --- | --- | --- |
| `uniforms` | `{ [string]: number \| boolean \| Style.Style \| { number } }?` | The program's batch uniforms by name, as for Shot.fire |
| `group` | `Group?` | The group whose group uniforms steer it |

### Type `Program`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `name` | `string` |  |
| `drive` | `(self: Program, shot: { handle: number }, options: DriveOptions?) -> ()` | Drives a shot that already exists with this program from now on: a laser program a straight or loose laser (Shot.createStraightLaser / Shot.createLooseLaser), a motion program any other shot but a curvy laser. The program starts over on it (AGE 0, spawn() next frame). Errors if the program cannot drive that shot. |

### Type `Group`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `set` | `(self: Group, name: string, value: number \| boolean \| Style.Style \| { number }) -> ()` | Sets a group uniform (by name) of every program its bullets run, from their next hook on. |
| `get` | `(self: Group, name: string) -> (number \| { number })?` | The value last set: a number, or a table of 2 or 3 numbers; nil if never set. |
| `count` | `(self: Group) -> number` | How many of its bullets are alive. |
| `deleteBullets` | `(self: Group, immediate: boolean?) -> number` | Deletes its bullets (with the delete effect unless `immediate`); returns how many. |

## rect

`require("@std/rect")`

Rectangles {x, y, width, height} (Types.rect), as the C# RectF has them: ways to make one, its edges, and moving, growing and
testing it. Every function gives a new table and leaves the one it was given alone.

sprite.destRect = Rect.centered(64, 64)                       -- -32, -32, 64, 64: centred on the object's position
sprite.destRect = System.screenRect()                         -- the whole screen (on a full-window layer such as "overlay")
sprite.sourceRect = Rect.offset(Rect.fromSize(32, 32), 32 * frameIndex, 0)   -- one frame of a strip

### Functions

- `Rect.new(x: number, y: number, width: number, height: number): Types.Rect` - {x, y, width, height} (the same as Types.rect).
- `Rect.fromLTRB(left: number, top: number, right: number, bottom: number): Types.Rect` - The old script API's convention: left, top, right, bottom (the same as Types.rectFromLTRB).
- `Rect.fromSize(width: number, height: number): Types.Rect` - 0, 0, width, height: from the origin, right and down.
- `Rect.centered(width: number, height: number): Types.Rect` - A rectangle of that size centred on the origin: -width/2, -height/2, width, height. As a sprite's destRect it centres the picture on the object's position.
- `Rect.fromCenter(x: number, y: number, width: number, height: number): Types.Rect` - A rectangle of that size centred on (x, y).
- `Rect.right(rect: Types.Rect): number` - The right edge: x + width (the left one is rect.x).
- `Rect.bottom(rect: Types.Rect): number` - The bottom edge: y + height (the top one is rect.y).
- `Rect.center(rect: Types.Rect): (number, number)` - The middle of the rectangle, as two numbers x, y.
- `Rect.contains(rect: Types.Rect, x: number, y: number): boolean` - True if the point is inside (the left and top edges count, the right and bottom ones do not).
- `Rect.intersects(a: Types.Rect, b: Types.Rect): boolean` - True if the two rectangles overlap (touching edges do not).
- `Rect.offset(rect: Types.Rect, dx: number, dy: number): Types.Rect` - The same rectangle moved by dx, dy.
- `Rect.inflate(rect: Types.Rect, dx: number, dy: number?): Types.Rect` - Larger by dx on the left and right and dy on the top and bottom (dy defaults to dx; smaller if negative), around the same centre.
- `Rect.scale(rect: Types.Rect, factor: number): Types.Rect` - Position and size times `factor`.

## rendertexture

`require("@std/rendertexture")`

Render-to-texture (the old RenderToTextureA1/B1) and hiding draw layers on screen (SetInvalidRenderPriorityA1).

Targets are named textures the size of the render area - the three reserved ones (RenderTexture.reserved) are free to use. Pass a
name to setTexture like a file path. Requests are carried out at the end of the frame, in order, before the layers are drawn.

### Functions

- `RenderTexture.reserved(index: number): string` - The name of reserved render target `index` (0-2) - GetReservedRenderTargetName.
- `RenderTexture.render(target: string, range: Layers.Range, clear: boolean?)` - RenderToTextureA1: draws the draw layers of `range` (@std/layers: a name, { from, to } or { space }) into `target`, hidden ones included. The frame's layers appear inside the stage frame's rectangle of the texture, as on screen. `clear` (default true) empties it first.
- `RenderTexture.renderObject(target: string, object: Objects.DanmakufuObject, clear: boolean?)` - RenderToTextureB1: draws one object into `target` in screen coordinates, even if it is hidden. `clear` defaults to false.
- `RenderTexture.setVisible(range: Layers.Range, visible: boolean)` - Hides or shows the draw layers of `range` on screen; their objects can still be drawn into textures (SetInvalidRenderPriorityA1).
- `RenderTexture.create(name: string, width: number?, height: number?): boolean` - CreateRenderTarget / CreateRenderTargetEx: a render target of your own, width x height pixels (the render size if left out), kept until Texture.unload(name). False if a picture of that name is in the way.
- `RenderTexture.clear(name: string, color: number?, rect: { left: number, top: number, right: number, bottom: number }?)` - ClearRenderTargetA1-A3: fills a render target with `color` (packed ARGB; transparent black if left out) - all of it, or only `rect` (pixels from its top-left corner) - at the end of the frame, in order with the render requests.
- `RenderTexture.showAll()` - Every draw layer visible again (ClearInvalidRenderPriority).

## replayfiles

`require("@std/replayfiles")`

Replays as objects: what one stage recorded (a stage replay), and a saved or to-be-saved replay of a whole run (a replay file: who played, when, and the stages). The engine holds the data; these are handles to it. Release what you no longer need; a stage replay must outlive the stage that records into it.

### Functions

- `Replay.newStage(): StageReplay` - An empty stage replay, to start a stage with so that it records.
- `Replay.newFile(playerName: string): ReplayFile` - An empty replay file played by `playerName`, dated now.
- `Replay.load(store: string, slot: number): ReplayFile?` - The replay file in a slot of a store, or nil.
- `Replay.list(store: string): { ReplayFile }` - Every replay file of a store, by slot.
- `Replay.fromLastRun(): ReplayFile?` - The stage that ran last as a replay file (what the engine's end screen offers to save), or nil if it recorded nothing.
- `Replay.slots(store: string): { ReplayInfo | boolean }` - The 99 slots of a store: false for an empty one, else its info.

### Type `StageReplay`

One stage's seed, keys and score. Empty (from newStage) it records when a stage is started with it.

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `score` | `(self: StageReplay) -> number` |  |
| `release` | `(self: StageReplay) -> ()` |  |

### Type `ReplayInfo`

| field | type | |
| --- | --- | --- |
| `index` | `number` |  |
| `userName` | `string` |  |
| `playerName` | `string` |  |
| `date` | `string` |  |
| `totalScore` | `number` |  |
| `stageCount` | `number` |  |

### Type `ReplayFile`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `info` | `(self: ReplayFile) -> ReplayInfo` |  |
| `checkPrograms` | `(self: ReplayFile) -> string?` | nil if the replay can be played back, else why not: a bullet program file it was recorded with has changed since (it would drift). A stage started with it checks this too. |
| `stage` | `(self: ReplayFile, n: number) -> StageReplay?` | A copy of the file's n-th stage (from 1) to play back, or nil if it has no such stage. |
| `addStage` | `(self: ReplayFile, stage: StageReplay) -> ()` | A copy of a stage replay joins the file's stages, and the score made in it (without what was carried in) the file's total. |
| `save` | `(self: ReplayFile, store: string, slot: number, userName: string) -> (boolean?, string?)` | Files the replay in a slot as played by `userName`. true, or nil and why (a file holding a continued stage is refused). |
| `canSave` | `(self: ReplayFile) -> boolean` | False when a stage of it was continued (StageRun:continue): its keys stop at the game over, so it would not play back, and save refuses it. |
| `setUserData` | `(self: ReplayFile, key: string, value: number \| boolean \| string \| { any }) -> ()` | SetReplayUserData: keeps a value with the file (saved with it; numbers, booleans, strings and lists of those). Set them before save. |
| `getUserData` | `(self: ReplayFile, key: string, default: any?) -> any?` | GetReplayUserData: the value, or `default` (nil if none). |
| `hasUserData` | `(self: ReplayFile, key: string) -> boolean` | IsReplayUserDataExists |
| `release` | `(self: ReplayFile) -> ()` |  |

## replayscenes

`require("@std/replayscenes")`

The replay screens: picking a saved replay to watch and saving the run that just ended (choosing a slot, then entering a name). Each is one function that waits as it goes: call it from a task and it returns when the screen is done.

### Functions

- `ReplayScenes.select(storeName: string, background: string?): Replay.ReplayFile?` - Lists the replays saved under `storeName` and returns the one the player picks, or nil when they cancel. The others are released.
- `ReplayScenes.save(storeName: string, background: string?, file: Replay.ReplayFile?): boolean` - Asks for a slot and a name and files `file` (by default the run that just ended) there under `storeName`. Cancel on the slot list saves nothing. Returns true if a replay was saved.

## rng

`require("@std/rng")`

Random numbers inside a bullet description: each bullet draws its own from the stage's random generator when it is fired. Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }

### Functions

- `Rng.range(min: number, max: number): Range` - A number in [min, max], drawn per bullet.
- `Rng.angle(): Range` - An angle in [0, 360], drawn per bullet.
- `Rng.isRange(value: any): boolean` - True for what Rng.range made.

### Type `Range`

## scene

`require("@std/scene")`

Scenes: the parts a game is made of (a title screen, a stage, a boss fight), each a function run on tasks of its own, that ends with
a result. A scene is started by another one and waited for like anything else, so a game is one tree of scenes:

local Scene = require("@std/scene")
local choice = Scene.play(titleScreen)              -- runs it, waits for it, returns what it returned
local fight = Scene.start(bossFight, steps)         -- runs it alongside: a handle to wait for, ask, or close
local results = Flow.await(fight)

The scene's function runs as the first task of a task group of its own; every task it spawns belongs to the scene too, and the scene
is over once the function has returned AND all those tasks have ended. Closing a scene, or ending the task that started it, stops all
of them. A scene started this frame first runs next frame (a spawned task runs at once), as a started script did in the original.

### Type `Scene`

| field | type | |
| --- | --- | --- |
| `isDone` | `(self: Scene) -> boolean` | True once the function has returned and every task of the scene has ended (or it was closed). |
| `result` | `(self: Scene) -> ...any` | What the function returned (nothing while it runs, or if the scene was closed before it returned). |
| `close` | `(self: Scene) -> ()` | Stops the scene and all its tasks now. |
| `poll` | `(self: Scene) -> (boolean, ...any)` | A scene is a waitable (Flow.await, Flow.race): done when it is, with its results. |
| `cancel` | `(self: Scene) -> ()` | What a race that drops it calls: closes it. |

## script

`require("@std/script")`

Running scripts from scripts.

### Functions

- `Script.start(child: ScriptTable): ChildScript` - The old LoadScript + StartScript: runs `child` (a table like the one a script file returns: initialize and mainLoop) as a script of its own - its own tasks, its own folder - alongside the caller.  local boss = Script.start(require("./boss")) while not boss:isClosed() do yield() end

### Type `ChildScript`

A script started with Script.start.

| field | type | |
| --- | --- | --- |
| `group` | `number` |  |
| `isClosed` | `(self: ChildScript) -> boolean` | True once the child has finished (or was closed). |
| `close` | `(self: ChildScript) -> ()` | Stops the child (the old CloseScript(id)). |

### Type `ScriptTable`

What a script file returns, or a class that has these.

| field | type | |
| --- | --- | --- |
| `initialize` | `((self: any) -> ())?` |  |
| `mainLoop` | `((self: any) -> ())?` |  |
| `[string]` | `any` |  |

## shader

`require("@std/shader")`

Shader programs of a script's own (the old ObjShader_*). A file that starts with `shader_type canvas_item;` or `shader_type spatial;` is
in the engine's Godot-style shader language (docs/scripting/shaders.md, "The shader language"). Otherwise it is
a GLSL file that follows the contract at the top of the engine's
Graphics/shaders/sprite2d.glsl (one file, `#ifdef VERTEX_SHADER` / `#ifdef FRAGMENT_SHADER`, no #version line). Values the script gives
it are `uniform`s of the shader, by name. To change how a whole range of render priorities looks (the old SetShaderI) draw them into a texture
(RenderTexture) and show it with a sprite that has the shader.
Shots and items with a picture of their own are drawn, as in ph3, many to a draw call: their place, turn, scale and colour are already
in their vertices (a_Position, a_Color), and g_Model is the identity and g_Color white.

local shader = Shader.load(script.directory() .. "Wave.glsl")
sprite:setShader(shader.path)
shader:setFloat("frame_", t)

### Functions

- `Shader.load(path: string): Shader` - Loads a shader file (or "builtin:<name>" for one of the engine's own). (Typed as always found: it is nil, with a reason, if the file cannot be read.) The values belong to the program: every object drawn with it sees them (see @std/material for values of one object's own); programs a script loads are let go of when its stage ends.

### Type `Shader`

| field | type | |
| --- | --- | --- |
| `path` | `string` | What setShader takes. |
| `setFloat` | `(self: Shader, name: string, value: number) -> ()` | `uniform float name;` |
| `setFloats` | `(self: Shader, name: string, values: { number }) -> ()` | `uniform vec2/vec3/vec4 name;` from 2-4 numbers, `mat3` from 9, `mat4` from 16 (column by column). |
| `setTexture` | `(self: Shader, name: string, texturePath: string) -> ()` | `uniform sampler2D name;` (texture units 1 and up): an image file, or a render target name (RenderTexture.reserved(n)). |
| `get` | `(self: Shader, name: string) -> (number \| { number })?` | What the uniform holds: a number, or the list of its numbers; nil for a sampler or an undeclared name. |
| `reset` | `(self: Shader, name: string) -> ()` | Back to the value the GLSL source gives it. |

## shape

`require("@std/shape")`

Where the bullets of one fire go: their count and angles (added to the motion's angle), how far from the fire point they start, and `stack` copies of each, each `stackSpeed` faster. Shape.ring{ n = 24 }   Shape.spread{ n = 5, arc = 60 }   Shape.ring{ n = 12, stack = 3, stackSpeed = 0.5, radius = 16 }

### Functions

- `Shape.single(options: Options?): Shape` - One bullet (the default), turned by `angle`.
- `Shape.ring(options: Options): Shape` - `n` bullets evenly around a circle, the first at `angle`.
- `Shape.spread(options: Options): Shape` - `n` bullets fanned over `arc` degrees, centred on `angle`.

### Type `Options`

| field | type | |
| --- | --- | --- |
| `n` | `number?` |  |
| `arc` | `number?` |  |
| `angle` | `number?` |  |
| `radius` | `number?` |  |
| `stack` | `number?` |  |
| `stackSpeed` | `number?` |  |

### Type `Shape`

| field | type | |
| --- | --- | --- |
| `count` | `(self: Shape) -> number` | How many bullets one fire makes. |

## shot

`require("@std/shot")`

A single bullet, laser or player shot, created and driven by the stage. Movement, drawing, leaving the screen and collisions all happen natively once it is made: nothing here has to be called every frame to keep it alive.

### Functions

- `Shot.fromHandle(handle: number): Shot` - The shot behind an object handle (one an event or a native call gave you).
- `Shot.fire(x: number, y: number, spec: BulletSpec.Spec): { Shot }` - Fires a bullet description from (x, y) in one native call, whatever the bullet count; returns the shots it made (fewer at the shot cap). Rng values are drawn per bullet, in shape order. Shot.fire(x, y, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 3 } })
- `Shot.fireOne(x: number, y: number, spec: BulletSpec.Spec): Shot` - Shot.fire for one bullet: the shot, or a dead one (isDeleted, every call does nothing) at the shot cap - never nil.
- `Shot.loadEnemyShotData(path: string): boolean` - Loads a shot-data sheet (the classic #UserShotData format): call it once before shots refer to its ids.
- `Shot.loadPlayerShotData(path: string): boolean` - The same for player shots (#UserShotData sheets the player's shots refer to).
- `Shot.all(owner: number?): { Shot }` - GetAllShotID: every shot of `owner` (an Enums.ShotOwner; Both by default).
- `Shot.count(): number` - Total live shots of both sides.
- `Shot.inCircle(owner: number, x: number, y: number, radius: number): { Shot }` - The shots of `owner` (an Enums.ShotOwner) inside a circle (at most 2000), to steer or inspect.
- `Shot.deleteInCircle(deleteType: number, effect: number, owner: number, cx: number, cy: number, radius: number?)` - Bomb or bullet-cancel effect: deletes every matching shot in the circle (or, with no radius, in the whole delete-clip region). `deleteType` is an Enums.ShotDeleteType, `effect` an Enums.ShotDeleteEffect, `owner` an Enums.ShotOwner.
- `Shot.createPlayerShot(x: number, y: number, speed: number, angle: number, damage: number, penetration: number, shotDataId: number): Shot?` - A player shot with a damage and a penetration (how many hits it survives).
- `Shot.createLooseLaser(x: number, y: number, speed: number, angle: number, length: number, width: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "conveyor belt" laser: grows from a fixed origin as it travels, its tail lagging behind the head.
- `Shot.createStraightLaser(x: number, y: number, angle: number, length: number, width: number, deleteFrame: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "telegraphed beam" laser: a fixed-direction ray that appears after `delay` frames and deletes itself after `deleteFrame` frames (0 = never).
- `Shot.createCurveLaser(x: number, y: number, speed: number, angle: number, length: number, width: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "snake" laser: a trail of connected nodes following the object's own path as it moves.
- `Shot.setDeleteEvent(effect: number, enabled: boolean)` - SetShotDeleteEventEnable: whether shots that disappear in this way (an Enums.ShotDeleteEffect) raise their stage event (Events.shotDeleted). All are on at the start.
- `Shot.setTextureFilter(minFilter: number, magFilter: number)` - SetShotTextureFilter: how every shot picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
- `Shot.dataInfo(graphic: number, player: boolean?): ShotDataInfo?` - GetShotDataInfoA1: what the shot sheet says about a graphic (the enemy sheet, or the player's with `player` true), or nil if there is no such graphic. The source rectangle is the first frame's; angular velocities are in degrees per frame.

### Type `LaserNode`

A node of a curve laser: a point, the heading the laser had there (degrees), how wide the laser is there (1 = as drawn) and a packed ARGB colour.

| field | type | |
| --- | --- | --- |
| `x` | `number` |  |
| `y` | `number` |  |
| `angle` | `number` |  |
| `widthScale` | `number` |  |
| `color` | `number` |  |

### Type `Shot` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `tipDecrement` | `number` | ObjCrLaser_SetTipDecrement: how much of the width of a curve laser's tail is shaved off (write-only). |
| `tipCapping` | `boolean` | ObjCrLaser_SetTipCapping: whether a curve laser's tip is closed off (write-only). |
| `nodeCount` | `(self: Shot) -> number` | How many nodes a curve laser has now. Nodes are numbered from 1 at the head; the chain changes every frame, so a number holds for the frame it was looked up in. |
| `getNode` | `(self: Shot, index: number) -> LaserNode?` | ObjCrLaser_GetNodePosition / GetNodeAngle / GetNodeWidthScale / GetNodeColor: node `index` as a table, or nil. |
| `nodes` | `(self: Shot) -> { LaserNode }` | ObjCrLaser_GetNodePointerList: every node, from the head. |
| `setNode` | `(self: Shot, index: number, x: number, y: number, angle: number, color: number?, widthScale: number?) -> ()` | ObjCrLaser_SetNode: replaces node `index` (a white opaque colour and a width scale of 1 by default). |
| `setNodePosition` | `(self: Shot, index: number, x: number, y: number) -> ()` | ObjCrLaser_SetNodePosition / SetNodeAngle / SetNodeWidthScale / SetNodeColor |
| `setNodeAngle` | `(self: Shot, index: number, angle: number) -> ()` |  |
| `setNodeWidthScale` | `(self: Shot, index: number, widthScale: number) -> ()` |  |
| `setNodeColor` | `(self: Shot, index: number, color: number) -> ()` |  |
| `addNode` | `(self: Shot, x: number, y: number, angle: number, color: number?, widthScale: number?) -> ()` | ObjCrLaser_AddNode: a new node at the head (the oldest one is dropped when the laser is longer than its length). |
| `spellResist` | `boolean` | A bomb or a spell does not clear this shot. |
| `intersectionEnable` | `boolean` | False makes the shot harmless (nothing can hit it or be hurt by it) until it is set back to true. |
| `setLaserSource` | `(self: Shot, enabled: boolean) -> ()` | Hides (false) or shows the round bullet at the start of a laser. |
| `deleteFrame` | `number` | Deletes the shot after this many frames, its delay not counted (write-only). |
| `eraseShots` | `boolean` | A player shot that clears the enemy shots it touches (write-only). |
| `autoDelete` | `boolean` | The shot is removed once it leaves the playfield (write-only). |
| `damage` | `number` |  |
| `penetration` | `number` | How many hits the shot survives. |
| `setHitCircle` | `(self: Shot, radius: number, offsetX: number?, offsetY: number?) -> ()` | The shot's own hit circle (offset from its centre and radius) instead of the one its graphic carries. On a laser the setHit and addHit areas replace its line or path, as offsets from its position (the head of a loose or curved laser). |
| `addHitCircle` | `(self: Shot, radius: number, offsetX: number, offsetY: number) -> ()` | One more hit circle besides the shot's own; setHitCircle replaces them all. |
| `setHitRect` | `(self: Shot, width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?) -> ()` | The shot's own hit rectangle, in stage offsets from it; width runs along angle (degrees). Replaces its other hit areas. |
| `addHitRect` | `(self: Shot, width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?) -> ()` | One more hit rectangle besides the shot's own. |
| `setHitCapsule` | `(self: Shot, radius: number, x1: number, y1: number, x2: number, y2: number) -> ()` | The shot's own hit capsule (everything within radius of a segment, in stage offsets from it). Replaces its other hit areas. |
| `addHitCapsule` | `(self: Shot, radius: number, x1: number, y1: number, x2: number, y2: number) -> ()` | One more hit capsule besides the shot's own. |
| `configureLaser` | `(self: Shot, length: number, renderWidth: number, hitWidth: number, angle: number) -> ()` | For a laser: its length, widths (drawn and hurting, in pixels) and, for a straight one, its heading. |
| `takeControl` | `(self: Shot) -> boolean` | Bullet programs, manual tier: pauses the shot's program (its hooks stop; AGE and state are kept) so the script moves it itself. False if the shot runs no program. |
| `release` | `(self: Shot, program: any?, options: { uniforms: { [string]: any }?, group: any? }?) -> boolean` | Hands the shot back: with no program, or the one it ran, that program resumes where it stopped; with another, that one starts over on it (AGE 0; `options` as for Program:drive). |
| `isControlled` | `boolean` | Whether a script has the shot (takeControl, until release). |
| `itemDistance` | `number` | ObjLaser_SetItemDistance: how far apart the items a laser leaves are when it turns into items (write-only; at least 0.1). |
| `setLaserEnd` | `(self: Shot, enabled: boolean, graphic: number?) -> ()` | ObjStLaser_SetEnd / SetEndGraphic: whether a straight laser draws a cloud at its far end too (off by default), and with which shot-data id (the start cloud's if left out). |
| `setLaserDelayScale` | `(self: Shot, sourceScale: number, endScale: number) -> ()` | ObjStLaser_SetDelayScale: the size of a straight laser's start and end clouds (1 and 1 by default). |
| `laserExpand` | `boolean` | ObjStLaser_SetPermitExpand / GetPermitExpand: whether a straight laser widens to its full width once its delay is over (true by default; false keeps it a thin warning line). |
| `laserAngle` | `number` | ObjStLaser_GetAngle: the heading of a straight laser in degrees (set it with configureLaser; read-only). |
| `laserLength` | `number` | ObjLaser_GetLength / GetRenderWidth / GetIntersectionWidth: a laser's length, drawn width and hurting width in pixels (read-only; set them with configureLaser). |
| `laserWidth` | `number` |  |
| `laserHitWidth` | `number` |  |
| `delay` | `number` | ObjShot_SetDelay / GetDelay: the frames the shot spends in its spawn animation, before it moves and can hurt. |
| `graphic` | `number` | ObjShot_SetGraphic: changes the shot-data id the shot is drawn with (write-only; read it back with imageId). |
| `owner` | `number` | ObjShot_SetOwnerType: whose shot it is, an Enums.ShotOwner (Player or Enemy) (write-only). |
| `fadeDelete` | `(self: Shot) -> ()` | ObjShot_FadeDelete: starts the fade-out; the shot is gone when it is over. |
| `toItem` | `(self: Shot) -> ()` | ObjShot_ToItem: turns the shot into an item where it is. |
| `deleteEffect` | `number` | ObjShot_SetFrameDeleteType: what happens when deleteFrame comes, an Enums.ShotDeleteEffect (write-only). |
| `spellFactor` | `boolean` | ObjShot_SetSpellFactor (write-only). |
| `itemChange` | `boolean` | ObjShot_SetItemChange: whether clearing the shot may leave an item (write-only). |
| `positionRounding` | `boolean` | ObjShot_SetPositionRounding: draw the shot at whole pixels (write-only). |
| `angleRounding` | `number` | ObjShot_SetAngleRounding: draw the shot's angle in steps of this many degrees; 0 turns it off (write-only). |
| `penetrateShots` | `boolean` | ObjShot_SetPenetrateShotEnable: a player shot that also loses life against enemy shots (write-only). |
| `fixedAngle` | `boolean` | ObjShot_SetFixedAngle: the picture does not turn with the heading (write-only; bullets only, not lasers). |
| `spin` | `number` | ObjShot_SetSpinAngularVelocity: the picture turns by this many degrees a frame (write-only; bullets only). |
| `setHitScale` | `(self: Shot, x: number, y: number?) -> ()` | ObjShot_SetIntersectionScaleX / Y / XY: stretches the shot's hit circles (y is x by default). |
| `grazeInvalidFrame` | `number` | ObjShot_SetGrazeInvalidFrame: the frames the shot cannot be grazed again after a graze (write-only). |
| `grazeFrame` | `number` | ObjShot_SetGrazeFrame: the frames left before the shot can be grazed (write-only). |
| `isGrazeValid` | `boolean` | ObjShot_IsValidGraze: whether the shot can be grazed now (read-only). |
| `enemyHitInterval` | `number` | ObjShot_SetEnemyIntersectionInvalidFrame: the frames an enemy this shot hit cannot be hit by it again (write-only). |
| `delayMotion` | `boolean` | ObjShot_SetDelayMotionEnable: the shot already moves during its delay (write-only). |
| `delaySpin` | `number` | ObjShot_SetDelayAngularVelocity: the delay picture turns by this many degrees a frame (write-only). |
| `delayGraphic` | `number` | ObjShot_SetDelayGraphic: the shot-data id of the delay picture (write-only). |
| `delayBlend` | `number` | ObjShot_SetDelayBlendType: an Enums.BlendMode (write-only). |
| `setDelayScale` | `(self: Shot, endValue: number, startValue: number, rate: number) -> ()` | ObjShot_SetDelayScaleParameter: the scale of the delay picture when the delay is over, when it starts, and how fast it gets there. |
| `setDelayAlpha` | `(self: Shot, endValue: number, startValue: number, rate: number) -> ()` | ObjShot_SetDelayAlphaParameter: the same for the alpha. |
| `setDelayMode` | `(self: Shot, mode: number, scaleEasing: number?, alphaEasing: number?) -> ()` | ObjShot_SetDelayMode: the style of the animation (0 the original, 1 like ZUN's) and the easing (Enums.LerpType) of the scale and of the alpha. As in the original, a delay runs its easing backwards: Accelerate behaves as Decelerate and the other way round. |
| `setDelayColor` | `(self: Shot, argb: number) -> ()` | ObjShot_SetDelayColor: the colour (a packed ARGB number, see @std/color) the delay picture is tinted with when delayColoring is on. |
| `delayColoring` | `boolean` | ObjShot_SetDelayColoringEnable (write-only). |
| `delayScaling` | `boolean` | ObjShot_SetDelayScalingEnable (write-only). |
| `imageId` | `(self: Shot) -> number` | The shot-data id (the graphic) the shot was made with (ObjShot_GetImageID). |
| `wasHit` | `(self: Shot) -> boolean` | True if a player shot touched an enemy since the last time this was asked. |

### Type `ShotDataInfo`

What GetShotDataInfoA1 tells about a graphic of a shot sheet.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `{ left: number, top: number, right: number, bottom: number }` |  |
| `blend` | `number` |  |
| `delayBlend` | `number` |  |
| `alpha` | `number` |  |
| `delayColor` | `number` |  |
| `delayGraphic` | `number` |  |
| `frameCount` | `number` |  |
| `fixedAngle` | `boolean` |  |
| `angularVelocityMin` | `number` |  |
| `angularVelocityMax` | `number` |  |
| `hitCircles` | `{ { x: number, y: number, radius: number } }` |  |

## signal

`require("@std/signal")`

Something that happens, that code can react to or wait for (Flow.await(signal) returns the values of its next fire).

local hit = Signal.new()
hit:connect(function(by) ... end, boss)   -- until disconnected, or the boss is deleted
hit:fire(shot)

A listener that errors is reported and does not stop the others. Listeners connected while a fire runs are first called on the
next fire.

### Functions

- `Signal.new(): Signal` - A signal of your own, with no listeners yet.

### Type `Connection`

| field | type | |
| --- | --- | --- |
| `disconnect` | `(self: Connection) -> ()` | Ends the connection (safe to call twice). |
| `connected` | `boolean` | True until disconnected (read-only). |

### Type `Stream`

Every fire since it was made, kept until read: Flow.await(stream) returns the values of the oldest one not read yet, or waits.

| field | type | |
| --- | --- | --- |
| `count` | `(self: Stream) -> number` | How many fires have not been read yet. |
| `poll` | `(self: Stream) -> ...any` | What Flow.await uses: takes the oldest fire: true and its values, or false. |
| `close` | `(self: Stream) -> ()` | Stops listening and forgets what was not read. |

### Type `Signal`

| field | type | |
| --- | --- | --- |
| `connect` | `(self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } \| Types.Task)?) -> Connection` | Calls fn with the values of every fire from now on. With an `owner` (a stage or drawn object, a task such as task.current(), or any table with isDeleted) the connection ends by itself once the owner is deleted (a task: once it has ended). |
| `once` | `(self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } \| Types.Task)?) -> Connection` | connect, for the next fire only. |
| `fire` | `(self: Signal, ...any) -> ()` | Calls every listener with these values, in the order they connected. |
| `stream` | `(self: Signal, owner: ({ isDeleted: boolean } \| Types.Task)?) -> Stream` | Every fire from now on, for a loop that must miss none: awaiting the signal itself again and again gives only the first of several fires in one frame. Ends with `owner` (the running task, unless given) or at close(). |
| `disconnectAll` | `(self: Signal) -> ()` |  |
| `listenerCount` | `(self: Signal) -> number` |  |
| `waiter` | `(self: Signal, owner: ({ isDeleted: boolean } \| Types.Task)?) -> { poll: () -> ...any, cancel: () -> () }` | What Flow.await uses: a poll that is done at the next fire after this call, returning true and the fire's values. |

## sound

`require("@std/sound")`

Fire-and-forget music and sound effects, and sound objects (the old ObjSound_*) that a script can steer.

### Functions

- `Sound.preload(path: string): boolean` - Preloads a file so playing it later does not read the disk; true if it loaded. It stays loaded until unload() or until the script closes (a stage that a package started may end meanwhile).
- `Sound.preloadAsync(path: string): AssetLoad.AssetLoad` - The same on a worker thread, so the game keeps running meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the file loaded. Playing a file that is still on its way waits for it.
- `Sound.unload(path: string)` - Forgets a preloaded file (RemoveSound); playing it again reads the disk.
- `Sound.playSe(path: string): boolean` - Plays a sound effect once, in the SE division; true if it started.
- `Sound.playBgm(path: string, loopStart: number?, loopEnd: number?): boolean` - Plays a file once as music, looping from `loopStart` to `loopEnd` seconds (0 = the end of the file).
- `Sound.stop(path: string, fadeMs: number?)` - Stops every sound playing `path`, fading out over `fadeMs` milliseconds if given.
- `Sound.stopAll(fadeMs: number?)` - Stops every sound, fading out over `fadeMs` milliseconds if given.
- `Sound.setDivisionVolume(division: number, volume: number)` - SetSoundDivisionVolumeRate / GetSoundDivisionVolumeRate: the master volume (0 to 1) of a division, for everything playing in it.
- `Sound.getDivisionVolume(division: number): number` - The master volume of a division, 0 to 1.
- `Sound.create(path: string, division: number?): SoundObject?` - ObjSound_Create + ObjSound_Load: a sound of its own. Nil if the file could not be loaded. `division` (Sound.Division, SE by default) picks the master volume it follows. Delete it when done (the engine also drops every sound object when the stage ends).

### Type `SoundObject`

A sound of its own (ObjSound): it does not start until play().

| field | type | |
| --- | --- | --- |
| `play` | `(self: SoundObject) -> ()` | Plays from where it is (from the start for a new or stopped one; a paused one carries on). |
| `pause` | `(self: SoundObject) -> ()` |  |
| `stop` | `(self: SoundObject, fadeMs: number?) -> ()` | ObjSound_Stop: stops and rewinds, fading out over `fadeMs` milliseconds if given. |
| `delete` | `(self: SoundObject) -> ()` |  |
| `isPlaying` | `boolean` | Read-only. |
| `isPaused` | `boolean` |  |
| `volume` | `number` | ObjSound_SetVolumeRate / GetVolumeRate, from 0 (silent) to 1 (the old rate divided by 100). |
| `pan` | `number` | ObjSound_SetPanRate: -1 (left) to 1 (right). |
| `pitch` | `number` | How fast it plays, 1 being as recorded (the pitch moves with the speed). |
| `loop` | `boolean` | ObjSound_SetLoopEnable |
| `division` | `number` | ObjSound_SetSoundDivision: a Sound.Division. |
| `setFrequency` | `(self: SoundObject, hertz: number) -> ()` | ObjSound_SetFrequency: plays as if the recording had `hertz` samples a second (pitch = hertz / sampleRate). |
| `setLoopTime` | `(self: SoundObject, startSeconds: number, endSeconds: number) -> ()` | ObjSound_SetLoopTime: the part that repeats, in seconds (an end of 0 is the end of the file). |
| `setLoopSamples` | `(self: SoundObject, startSample: number, endSample: number) -> ()` | ObjSound_SetLoopSampleCount: the same in samples. |
| `seek` | `(self: SoundObject, seconds: number) -> ()` | ObjSound_Seek: carries on from there. |
| `seekSamples` | `(self: SoundObject, samples: number) -> ()` |  |
| `fade` | `(self: SoundObject, rate: number) -> ()` | ObjSound_SetFade: ramps the volume up (rate above 0) or down (below 0) by |rate| of the full volume each second; 0 stops the ramp. |
| `position` | `number` | Where it is, in seconds and in samples (read-only). |
| `positionSamples` | `number` |  |
| `length` | `number` | How long it is (read-only). |
| `lengthSamples` | `number` |  |
| `format` | `number` | A Sound.Format (read-only). |
| `channels` | `number` |  |
| `sampleRate` | `number` |  |
| `bytesPerSample` | `number` |  |

## spellarea

`require("@std/spellarea")`

A player bomb's damage area (the old ObjSpell): invisible; hurts the enemies it overlaps and, unless told otherwise, erases the enemy shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.

### Functions

- `SpellArea.create(): SpellArea?` - nil if the stage cannot make another.

### Type `SpellArea` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `damage` | `number` | Damage per frame to an enemy inside the area. |
| `eraseShot` | `boolean` | Whether enemy shots in the area are erased (on by default). |
| `setCircle` | `(self: SpellArea, x: number, y: number, radius: number) -> ()` | The circle, in playfield coordinates; valid for this frame only. |
| `setRect` | `(self: SpellArea, x: number, y: number, width: number, height: number, angle: number?, cornerRadius: number?) -> ()` | A rectangle, in playfield coordinates; width runs along angle (degrees). Valid for this frame only. |
| `setCapsule` | `(self: SpellArea, x1: number, y1: number, x2: number, y2: number, radius: number) -> ()` | A capsule (everything within radius of a segment), in playfield coordinates. Valid for this frame only. |

## stage

`require("@std/stage")`

Stage-wide queries: the playfield rectangle, the score counters and the replay-safe random generator.

### Functions

- `Stage.frame(): Types.Rect` - The playfield (the STG frame) in screen pixels, as a rectangle {x, y, width, height}.
- `Stage.frameWidth(): number` - GetStgFrameWidth: the playfield's width in pixels.
- `Stage.frameHeight(): number` - GetStgFrameHeight: the playfield's height in pixels.
- `Stage.setFrame(rect: Types.Rect)` - SetStgFrame: moves and sizes the playfield on the screen.
- `Stage.getScore(): number` - GetScore
- `Stage.setScore(value: number)` - Sets the score.
- `Stage.addScore(delta: number)` - AddScore
- `Stage.getGraze(): number` - GetGraze: how many shots the player grazed this stage.
- `Stage.setGraze(value: number)` - SetGraze
- `Stage.addGraze(delta: number)` - AddGraze
- `Stage.getPoint(): number` - GetPoint: the point items collected this stage.
- `Stage.setPoint(value: number)` - SetPoint
- `Stage.addPoint(delta: number)` - AddPoint
- `Stage.rand(min: number, max: number): number` - A real number in [min, max] from the stage's random generator. Use this (there is no math.random) so replays stay the same.
- `Stage.randInt(min: number, max: number): number` - An integer in [min, max] (inclusive) from the stage's random generator.
- `Stage.randCount(): number` - count_rand / reset_count_rand: how many numbers rand and randInt gave since the count was last reset.
- `Stage.resetRandCount()` - reset_count_rand: starts randCount again from 0.
- `Stage.getRandSeed(): number` - The seed of the random generator; setting it restarts the sequence (what a replay restores).
- `Stage.setRandSeed(seed: number)` - Restarts the random generator from `seed`.
- `Stage.nearestEnemyPositions(x: number, y: number, count: number): { { x: number, y: number } }` - The positions of up to `count` enemy hit areas, nearest first.
- `Stage.nearestEnemyPosition(x: number, y: number): (number?, number?)` - The position of the enemy hit area closest to (x, y): x, y, or nothing if there is none.
- `Stage.shake(x: number, y: number)` - Shifts everything inside the playfield by (x, y) pixels (the bomb's screen shake). (0, 0) puts it back.
- `Stage.setHitboxDisplay(enabled: boolean)` - Debugging: draws every hit area the collision checks test over the stage (--show-hitboxes turns it on in every stage).
- `Stage.isHitboxDisplayEnabled(): boolean` - Whether the hit areas are drawn (setHitboxDisplay, the --show-hitboxes flag).
- `Stage.setShotDrawLayers(shots: string, items: string)` - The draw layers (frame ones, @std/layers) of shots and of items made from now on: "bullets" and "items" at first.
- `Stage.setShotAutoDeleteClip(left: number, top: number, right: number, bottom: number)` - SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 each by default).
- `Stage.setDefaultBonusItems(enabled: boolean)` - Whether a shot cleared into an item makes the engine's own bonus item.
- `Stage.takePlayerShotHits(): number` - The number of player shots that touched an enemy since the last call (it starts the count again).
- `Stage.closeStage()` - Ends the whole stage right now, with no end delay (the old CloseStgScene()), and the script that asked.
- `Stage.currentFps(): number` - GetCurrentFps: the frames the engine is managing per second right now (60 when it keeps up).
- `Stage.currentFrame(): number` - GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
- `Stage.isReplay(): boolean` - True while a recorded stage is being played back.
- `Stage.startSlow(fps: number)` - StartSlow: the whole stage (enemies, shots, items, scripts) advances only `fps` frames in every 60 until stopSlow is called.
- `Stage.stopSlow()` - StopSlow: back to the normal pace.
- `Stage.setGameOverDelay(frames: number)` - How many frames the stage keeps running after the player has lost the last life (default 0: it ends at once and the stage script's tasks are cut). With a delay the script goes on, and can call closeStage itself when it has shown what it wants to.

## stages

`require("@std/stages")`

Starting stages from a package script: a package is not a stage itself, it plays stages when it needs them, with the default player and HUD around the stage script. Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it follows that script: pausing the package's own tasks pauses it, and unloading the package ends it. With holdWhenOver an ended stage stays on screen, frozen, until run:close(); run:continue(lives) brings back a player who went out.

### Functions

- `Stages.start(scriptPath: string, options: StartOptions?): StageRun` - Starts the stage script at `scriptPath` (relative to the game folder).
- `Stages.play(scriptPath: string, options: StartOptions?): number` - Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult. A held stage is closed before this returns: hold one with Stages.start.

### Type `StageState`

What a stage hands on to the next one: the stage's numbers and its player's.

| field | type | |
| --- | --- | --- |
| `score` | `number` |  |
| `graze` | `number` |  |
| `point` | `number` |  |
| `life` | `number` | Lives left. |
| `spell` | `number` | Bombs left. |
| `power` | `number` |  |
| `deathbombFrames` | `number` | The length of the deathbomb window after a hit, in frames. |
| `x` | `number?` | Where the player was, in playfield coordinates (nil when the stage had no player). Set both to nil for the player script's own start. |
| `y` | `number?` |  |

### Type `Carry`

A state to start a stage with: a run's endState(), or only some fields (the others are 0, 2 lives, 3 bombs, power 1, 15 frames, and the place where the player script puts its player).

| field | type | |
| --- | --- | --- |
| `score` | `number?` |  |
| `graze` | `number?` |  |
| `point` | `number?` |  |
| `life` | `number?` |  |
| `spell` | `number?` |  |
| `power` | `number?` |  |
| `deathbombFrames` | `number?` |  |
| `x` | `number?` |  |
| `y` | `number?` |  |

### Type `StageRun`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `isFinished` | `(self: StageRun) -> boolean` | True once the stage has ended. |
| `result` | `(self: StageRun) -> number` | An Enums.StageResult: Running while it goes. |
| `endState` | `(self: StageRun) -> StageState` | What the stage ended with, to carry into the next one (`carry`). It is a copy, and stays available after the stage is closed. An error while the stage still goes on. |
| `terminate` | `(self: StageRun) -> ()` | Ends the stage right now, held or not. |
| `isHeld` | `(self: StageRun) -> boolean` | True while the stage has ended but is held, frozen on screen (started with holdWhenOver), until close() or a continue. |
| `close` | `(self: StageRun) -> ()` | Tears a held stage down: its scripts stop, and its objects, shots and player go. Nothing for a stage that is not held. |
| `continue` | `(self: StageRun, lives: number) -> boolean` | A continue: a held stage whose player went out goes on from where it stopped, the player back with `lives`. False when it cannot be continued (not held, not a player-out end, or a replay played back). A stage being recorded is marked continued, and a replay file holding it cannot be saved. |
| `continues` | `(self: StageRun) -> number` | How many times the stage was continued. |
| `setPaused` | `(self: StageRun, paused: boolean) -> ()` | While paused nothing of the stage advances: the package decides when and runs its own menu meanwhile. A stage that plays a replay cannot be paused. |
| `isPaused` | `(self: StageRun) -> boolean` |  |
| `isReplay` | `(self: StageRun) -> boolean` | True while a recorded stage is being played back. |
| `playerReplayName` | `(self: StageRun) -> string` | The player script's replay name: what a saved replay shows as the player. |
| `poll` | `(self: StageRun) -> (boolean, number?)` | A stage run is a waitable (Flow.await, Flow.race): done once the stage has ended, with its Enums.StageResult. |
| `cancel` | `(self: StageRun) -> ()` | What a race that drops it calls: ends the stage. |

### Type `StartOptions`

| field | type | |
| --- | --- | --- |
| `player` | `string?` | The player script's path (default: the default player). |
| `replay` | `Replay.StageReplay?` | A stage replay: an empty one is recorded into, a recorded one is played back. |
| `holdWhenOver` | `boolean?` | Hold the stage when it ends: it stays on screen, frozen, until run:close(), for a game over, continue or stage clear screen over it. (A stage whose player goes out is held at once; a cleared one after its 300 frames.) |
| `carry` | `Carry?` | What the stage goes on from: the score, graze, points, lives, bombs, power and place of the player, usually the endState() of the stage before. It goes over what the player script gives its player. Without it the stage starts afresh. A recording keeps it, and a stage that plays a replay back starts with what the recorded one did instead. |
| `carryAreas` | `{ string }?` | The names of the common data areas that go from stage to stage (a gauge, collected items ...). They are there for every stage anyway; naming them makes a recording keep them as they are when the stage starts, and playing it back put them back. |
| `transition` | `(boolean \| number \| { fade: number? })?` | Engine-owned freeze-until-ready transition from the previous screen into this stage: true (default 16-frame fade), a number of fade frames, or `{ fade = frames }`. Holds the previous frame across stage teardown and startup so there are no black frames. |

## stgobject

`require("@std/stgobject")`

Base of everything created inside the stage (shots, enemies, items, the player): a handle into the stage's own object space plus the movement every such object shares - the old ObjMove_* functions. Enemies and the player also have the sprite members of @std/stgsprite.

### Type `EmitOptions` (also everything in `BulletSpec.Spec`)

What obj:emit takes: a bullet description, how often and how many times.

| field | type | |
| --- | --- | --- |
| `every` | `number?` | Frames between fires (default 1). |
| `times` | `number?` | How many fires (default: until stopped). |

### Type `Emitter`

An emitter (obj:emit): Flow.await waits for it; a race that drops it stops it.

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `stop` | `(self: Emitter) -> ()` |  |
| `isActive` | `(self: Emitter) -> boolean` | True while it has fires left and its object exists. |
| `poll` | `(self: Emitter) -> boolean` |  |
| `cancel` | `(self: Emitter) -> ()` |  |

### Type `StgObject`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `isDeleted` | `boolean` | True once the object was deleted (read-only). |
| `x` | `number` |  |
| `y` | `number` |  |
| `speed` | `number` | px/frame; it combines with directionAngle through the object's own move pattern every frame. |
| `directionAngle` | `number` | Degrees, 0 = +X, increasing clockwise (the original Danmakufu convention). |
| `delete` | `(self: StgObject) -> ()` | Deletes the object (also happens when it leaves the screen, is shot down ...). |
| `setShader` | `(self: StgObject, path: string) -> boolean` | ObjRender_SetShaderO: the shader the object is drawn with (a GLSL file following sprite2d.glsl's contract, or "builtin:<name>"). True if it loaded and the object took it (not a built-in item such as power or point; items of an item data sheet do). |
| `resetShader` | `(self: StgObject) -> ()` | ObjShader_ResetShader: back to the engine's own shader. |
| `setMaterial` | `(self: StgObject, material: { handle: number }) -> boolean` | Draws the object with a material (@std/material). True if it took it (not a built-in item); resetShader takes it off. |
| `moveTo` | `(self: StgObject, x: number, y: number, frames: number, lerp: number?) -> number` | ObjMove_SetDestAtFrame: moves to (x, y) over `frames` frames, replacing the current movement. `lerp` is an Enums.LerpType. Returns `frames`, so the move can be waited for: Flow.await(boss:moveTo(x, y, 60)). |
| `move` | `(self: StgObject, motion: Motion.Motion) -> number` | Moves by a Motion from now on, as a bullet fired with it would, in place of how it moved and of any changes still coming: the start at once (`aim` from where the object is), each :after change that many frames from now. Returns the frames until the last change, so the moves can be waited for. |
| `spawn` | `<T...>(self: StgObject, f: (T...) -> (), T...) -> Types.Task` | A task that belongs to the object: f(...) runs like task.spawn's and ends at the wait it is in once the object is deleted, as do the tasks it spawns. No more `while not obj.isDeleted` loops. |
| `ownTask` | `(self: StgObject) -> ()` | The running task belongs to the object from here on: it ends at its next wait once the object is deleted. If the object is already gone the task ends here. |
| `deleted` | `Types.Waitable` | Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only). |
| `emit` | `(self: StgObject, options: EmitOptions) -> Emitter` | Fires a bullet description from the object's position every `every` frames, `times` times, for as long as the object exists - natively, with no script call per bullet. The first fire is in this frame. The script is not over while it still fires. |
| `moveToAtSpeed` | `(self: StgObject, x: number, y: number, speed: number) -> ()` | ObjMove_SetDestAtSpeed: replaces the movement with one towards (x, y) at this speed. |
| `moveToWeighted` | `(self: StgObject, x: number, y: number, weight: number, maxSpeed: number) -> ()` | ObjMove_SetDestAtWeight: replaces the movement with one towards (x, y) that slows down as it gets there: `weight` is how quickly, `maxSpeed` the top speed. |
| `acceleration` | `number` | ObjMove_SetAcceleration (write-only). Like the next four, it changes the movement the object has; a different kind of movement is turned into the kind that has the value, keeping the motion it had. |
| `maxSpeed` | `number` | ObjMove_SetMaxSpeed (write-only). |
| `angularVelocity` | `number` | ObjMove_SetAngularVelocity, in degrees (write-only). |
| `angularAcceleration` | `number` | ObjMove_SetAngularAcceleration, in degrees (write-only). |
| `angularMaxVelocity` | `number` | ObjMove_SetAngularMaxVelocity, in degrees (write-only). |
| `speedX` | `number` | ObjMove_SetSpeedX / GetSpeedX: the velocity along the x axis. |
| `speedY` | `number` | ObjMove_SetSpeedY / GetSpeedY |
| `setSpeedXY` | `(self: StgObject, x: number, y: number) -> ()` | ObjMove_SetSpeedXY |
| `processMovement` | `boolean` | ObjMove_SetProcessMovement / GetProcessMovement: false stops the object moving by itself (its speed is kept). |
| `objectType` | `number` | Obj_GetType: an Enums.ObjectType (read-only). |
| `existFrame` | `number` | Obj_GetExistFrame: the frames the object has lived (read-only). |
| `isIntersected` | `boolean` | ObjCol_IsIntersected: something touched the object last frame (read-only; shots, enemies, the player and bombs). |
| `intersectedCount` | `number` | ObjCol_GetIntersectedCount: how many times (read-only). |
| `intersectedEnemies` | `(self: StgObject) -> { any }` | ObjCol_GetListOfIntersectedEnemyID: the enemies that touched the object last frame. |
| `intersectedShots` | `(self: StgObject, owner: number) -> { any }` | ObjCol_GetListOfIntersectedShotID: the shots of `owner` (an Enums.ShotOwner: Player or Enemy) that touched the object last frame. |
| `intersects` | `(self: StgObject, other: StgObject) -> boolean` | IsIntersected_Obj_Obj: whether a hit area of this object overlaps one of `other` right now. |
| `intersectsAll` | `(self: StgObject, other: StgObject) -> boolean` | IsIntersected_Obj_Obj_All: whether every hit area of both objects overlaps at least one of the other's. |
| `alpha` | `number` | 0 (invisible) to 255; write-only. The `Objects.*` setters do not reach stage objects, these do. |
| `visible` | `boolean` | False stops the object being drawn; write-only. |
| `blendMode` | `number` | An `Enums.BlendMode`; write-only. An object that never gets one draws with the `render` of its shot or item data. |
| `setColor` | `(self: StgObject, r: number, g: number, b: number) -> ()` | The colour the picture is multiplied with (0-255 each). |
| `setAngleZ` | `(self: StgObject, degrees: number) -> ()` | Turns the picture round its middle, in degrees. |
| `setScale` | `(self: StgObject, x: number, y: number?) -> ()` | Scales the picture (y defaults to x). |

## stgsprite

`require("@std/stgsprite")`

A stage object drawn as a sprite of its own picture: an enemy or the player (shots and items take theirs from a shot or item sheet). Give it a texture and its rectangles, or let a sprite animation file pick them (animate).

### Type `Anim`

The values an object's animation rules read (obj.anim): set any name to a number or a boolean.

| field | type | |
| --- | --- | --- |
| `isPlaying` | `(self: Anim, clip: string) -> boolean` | True if the object shows the clip `clip` now. |
| `[string]` | `any` |  |

### Type `StgSpriteObject` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `setTexture` | `(self: StgSpriteObject, path: string) -> ()` | ObjPrim_SetTexture: the picture the object is drawn from. |
| `setSourceRect` | `(self: StgSpriteObject, rect: Types.Rect) -> ()` | The part of the texture the object shows. |
| `setDestCenter` | `(self: StgSpriteObject) -> ()` | ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect). |
| `setDestRect` | `(self: StgSpriteObject, rect: Types.Rect) -> ()` |  |
| `animate` | `(self: StgSpriteObject, path: string) -> boolean` | Animates the object with a sprite animation file (frames, clips, and rules picking the clip from its movement and from obj.anim); the stage shows the right frame every frame. False if the file is missing or malformed. |
| `stopAnimating` | `(self: StgSpriteObject) -> ()` | Stops animating the object: it keeps the frame it shows. |
| `anim` | `Anim` | The values its animation rules read, by name (true/false count as 1/0, unset is 0): boss.anim.concentrate = true. |

## style

`require("@std/style")`

How a bullet looks: a graphic of the loaded shot sheet (a DS id) and the frames of its spawn effect. A bare graphic id works anywhere a style is asked for. local Small = Style.new{ graphic = DS.BALL_S_BLUE, delay = 60 }

### Functions

- `Style.new(options: { graphic: number, delay: number? }): Style` - A style: the graphic (a DS id) and the frames of its spawn effect (`delay`, 0 by default).
- `Style.resolve(style: Style | number): (number, number)` - The graphic and delay of a style or a bare id.

### Type `Style`

| field | type | |
| --- | --- | --- |
| `graphic` | `number` |  |
| `delay` | `number` |  |
| `withDelay` | `(self: Style, delay: number) -> Style` | This style with another delay. |

## system

`require("@std/system")`

The machine the game runs on: the window and the picture, how fast the game is going, and the clock. None of it is recorded in a replay, so it is for what is shown and logged, never for what a stage decides.

### Functions

- `System.renderSize(): (number, number)` - GetScreenWidth / GetScreenHeight: the size of the picture the game draws (the render area, 640x480 by default).
- `System.screenRect(): Types.Rect` - The whole picture the game draws, {0, 0, renderSize}: sprite.destRect = System.screenRect() covers the screen from a full-window layer (Layers.default.overlay, Layers.default.backdrop).
- `System.windowSize(): (number, number)` - GetWindowedWidth / GetWindowedHeight: the size of the window.
- `System.monitorSize(): (number, number)` - GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (0, 0 if it cannot be told).
- `System.configWindowTitle(): string` - GetConfigWindowTitle: the title the game was set up with (window.title of th_dnh.def).
- `System.setWindowTitle(title: string)` - SetWindowTitle: the text on the title bar.
- `System.setUnfocusedProcessing(enable: boolean)` - SetEnableUnfocusedProcessing: keep running while another window has the focus (the game waits otherwise; window.unfocusedProcessing of th_dnh.def sets it at the start).
- `System.isFullscreen(): boolean` - IsFullscreenMode
- `System.isWindowFocused(): boolean` - IsWindowFocused
- `System.updateFps(): number` - GetCurrentUpdateFps / GetCurrentRenderFps: how many updates and how many pictures a second the game is managing now.
- `System.renderFps(): number` - GetCurrentRenderFps: pictures drawn per second.
- `System.lastUpdateMs(): number` - GetLastFrameUpdateSpeed: how long the last frame's logic (input, scripts, stage) took, in milliseconds. Wall-clock time: show it, never let it steer the game.
- `System.lastRenderMs(): number` - GetLastFrameRenderSpeed: how long drawing the last frame took, in milliseconds.
- `System.saveSnapshot(path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?)` - SaveSnapShotA1-A3: writes the screen as last drawn to `path` (all of it, or `rect`), in the format its extension names unless `format` says otherwise. The same rules as Texture.save.
- `System.isFastMode(): boolean` - IsEngineFastMode: the fast-forward key is held.
- `System.timeMilliseconds(): number` - GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, in milliseconds / nanoseconds since 1970.
- `System.timeNanoseconds(): number` - GetSystemTimeNanoS: the wall clock, in nanoseconds since 1970.
- `System.dateTime(): string` - GetCurrentDateTimeS: the local date and time as "YYYYMMDDhhmmss".

## textmenu

`require("@std/textmenu")`

The menus of the engine's own screens: a vertical text menu, and the arrow keys as a cursor.

### Functions

- `TextMenu.makeText(content: string, x: number, y: number, size: number, borderWidth: number?): Objects.Text` - A line of text in the look of the engine's menus: blue letters with a white border, on the stage layer.
- `TextMenu.new(labels: { string }, x: number, y: number, pitch: number?): TextMenu` - A menu with one entry per label, the first at (x, y), `pitch` pixels (default 32) apart.
- `DirectionPad.new(delay: number?, interval: number?): DirectionPad` - A pad that repeats after `delay` frames held (20 by default), then every `interval` frames (10 by default).

### Type `TextMenu`

A vertical menu: up and down (with hold-repeat) move, OK picks; the selected entry glows.

| field | type | |
| --- | --- | --- |
| `items` | `{ Objects.Text }` |  |
| `glows` | `{ Objects.Text }` |  |
| `selected` | `number` | The selected entry, from 0. |
| `update` | `(self: TextMenu) -> number?` | One frame of input: the number (from 1) of the chosen entry, or nil while still choosing. |
| `delete` | `(self: TextMenu) -> ()` |  |

### Type `DirectionPad`

The arrow keys as a menu cursor: one step on the press, then (after a delay) a step every few frames while held.

| field | type | |
| --- | --- | --- |
| `delay` | `number` |  |
| `interval` | `number` |  |
| `update` | `(self: DirectionPad) -> (number, number)` | The step to take this frame as dx, dy: 0, 0 for none. |

## texture

`require("@std/texture")`

Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.

### Functions

- `Texture.load(path: string): boolean` - LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
- `Texture.loadAsync(path: string): AssetLoad.AssetLoad` - LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the picture loaded.
- `Texture.pending(): number` - How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
- `Texture.unload(path: string)` - RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
- `Texture.encode(name: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): string?` - A picture encoded as an image file (a string of bytes), or nil if there is no such texture. "" is the screen as last drawn; `format` is an Enums.ImageFormat (PNG if left out).
- `Texture.save(name: string, path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?)` - SaveRenderedTextureA1-A3: writes a picture to `path`, in the format its extension names unless `format` says otherwise. Follows the fs rules; true, or false and why.
- `Texture.size(path: string): (number?, number?)` - GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or nil if it cannot be loaded (or is still on its way from loadAsync). A picture not loaded yet is loaded now.

## transition

`require("@std/transition")`

Scene transitions: the picture on screen when the transition is started is kept and drawn over whatever comes next, fading away.

### Functions

- `Transition.capture()` - Keeps the picture that is on screen now (the last frame drawn: whatever is made before the next frame is not in it).
- `Transition.hold()` - Captures the last drawn frame and holds it fullscreen at full opacity in the engine's transition overlay until release() is called. Survives stage teardowns so loading or priming the next stage never flashes black.
- `Transition.release(fadeFrames: number?)` - Begins fading a held transition out over `fadeFrames` frames (default 16; <= 0 clears immediately).
- `Transition.clear()` - Immediately clears any held or fading engine transition overlay.
- `Transition.fade(step: number?)` - Draws a copy of what was on screen over the next scenes, reducing its alpha by `step` per frame (default 16). Call it in the same frame the next scene is started. Returns at once; the fade runs as a task of the calling script.

## tween

`require("@std/tween")`

Tweens: a value changes from where it is to a target over a number of frames, along an easing curve (@std/ease).

local fade = Tween.to(title, { alpha = 0, scale = Types.vec3(2, 2, 1) }, 30, { ease = Ease.outCubic })
Flow.await(fade)                                  -- a task: fade:cancel(), fade:isDone(), Flow.race ...
Tween.play(title, { alpha = 255 }, 20)            -- the same in the running task: returns once it is done
Tween.value(0, 1, 60, function(v) music.volume = v end)
Tween.to(boss, { alpha = 128, color = Types.rgb(255, 64, 64) }, 30)   -- a stage object's looks

Over `frames` frames the value is from + (to - from) * ease(k / frames) for k = 1 .. frames, exactly `to` on the last one. The
first step is made when the tween starts running: at once for play, and for to and value too (a task spawned from a task runs at
once, up to its first wait). play returns in the frame the target is set; a task waiting for one started by to or value sees it done the frame after. 0 frames or fewer set
the target at once. The start is read when the tween
starts. A newer tween of the same property of the same object takes it over; a tween of an object ends when the object is
deleted; stopping a tween leaves the value where it is; a repeating tween whose task is asked to stop (requestStop) ends after the
round it is on. Drawn objects take any property that holds a number, a vector, a colour
or a rectangle; stage objects take alpha, color, scale (a number or {x, y}) and angleZ.

### Functions

- `Tween.to(target: any, props: { [string]: any }, frames: number, options: Options?): Types.Task` - Changes the properties of `target` (a drawn or stage object) to `props` over `frames` frames, as a task of its own that belongs to the object. Returns the task: wait for it with Flow.await, cancel() stops it where it is.
- `Tween.play(target: any, props: { [string]: any }, frames: number, options: Options?)` - Tween.to, run in the running task: returns once the tween is done (or the object is deleted).

### Type `Options`

What a tween takes besides the target and the frames; every field may be left out.

| field | type | |
| --- | --- | --- |
| `ease` | `(Ease.Easing \| number)?` | The curve: a function of t, or an Enums.LerpType. Linear if left out. |
| `delay` | `number?` | Frames to wait before the first step. |
| `repeats` | `number?` | How many more times to play it (-1: for ever). |
| `yoyo` | `boolean?` | Play every other time backwards. |
| `from` | `{ [string]: any }?` | Where to start instead of the present value: a table of properties (to, play), or nothing (value takes its start as an argument). |
| `owner` | `{ spawn: (self: any, f: () -> ()) -> Types.Task }?` | For value: the object the tween belongs to; it ends when the object is deleted. |
| `whole` | `boolean?` | For value: round numbers to whole ones (half to even). |

## types

`require("@std/types")`

Plain value helpers: rectangles, colours and 3D vectors are tables with named fields.

### Functions

- `Types.rect(x: number, y: number, width: number, height: number): Rect` - A rectangle {x, y, width, height}.
- `Types.rectFromLTRB(left: number, top: number, right: number, bottom: number): Rect` - The old script API's rectangle convention: left, top, right, bottom.
- `Types.rgb(r: number, g: number?, b: number?): Rgb` - A colour {r, g, b}, each 0-255. With one number, a grey: Types.rgb(128) is {128, 128, 128}.
- `Types.rgba(r: number, g: number?, b: number?, a: number?): Rgba` - A colour with alpha {r, g, b, a}, each 0-255 (a defaults to 255, opaque). With one number, every part that number, alpha included: Types.rgba(0) is transparent.
- `Types.vec2(x: number, y: number): Vec2` - A vector {x, y}: a 2D object's position or scale.
- `Types.vec3(x: number, y: number?, z: number?): Vec3` - A vector {x, y, z}; z defaults to 0.
- `Types.uv(u: number, v: number): Uv` - Texture coordinates {u, v}, as 0..1 fractions of the texture's width and height.
- `Types.roundEven(value: number): number` - Rounds half to even, as the host's Math.Round does (math.floor(x + 0.5) rounds halves up).
- `Types.truncate(value: number): number` - Cuts the fraction off (towards zero), as a cast to an integer does.
- `Types.clamp(value: number, low: number, high: number): number` - `value` kept within [low, high].

### Type `Rect`

### Type `Rgb`

### Type `Rgba`

A colour with alpha (0 invisible, 255 opaque).

### Type `Vec2`

Where a 2D object is, or its size factor across and down.

### Type `Vec3`

### Type `Uv`

Texture coordinates, as 0..1 fractions of the texture's width and height.

### Type `Task`

A running task (task.spawn, obj:spawn return one); the same as the engine's Task.

| field | type | |
| --- | --- | --- |
| `cancel` | `(self: Task) -> ()` |  |
| `isDone` | `(self: Task) -> boolean` |  |
| `requestStop` | `(self: Task) -> ()` |  |
| `stopRequested` | `(self: Task) -> boolean` |  |
| `whenStopRequested` | `(self: Task) -> { poll: () -> boolean }` |  |

### Type `Waitable`

Something Flow.await can wait for that is not a number, a task, a signal or a function: done once poll() returns true (the values after it are what the wait returns). A race that drops it calls cancel() if there is one.
