# Scripting in Luau

Luau scripts are plain `.lua` (or `.luau`) files that the engine loads from source: no SDK, no build step. Edit a file while the
game runs and the stage restarts by itself (the script, the modules it `require`s, and the bundled library are all watched).
Luau is the engine's second scripting language, beside C# ([Scripting in C#](dotnet.md)), and the one that needs no SDK. The [API reference](api-reference.md) lists the standard library; [porting from .dnh](porting-from-dnh.md) is the guide
for bringing over a script written in the original Danmakufu language.

A worked example: `script/ExRumia/` (a boss stage and a package with title, replay and end screens) and
`script/player/default_player/RumiaPlayer.lua` in the game folder.

## A script file

A file starts with header comments and returns a table:

```lua
--@kind stage
--@title My first stage
--@text Shown under the title in the script list

local Stage = require("@std/stage")
local Events = require("@std/events")

return {
  initialize = function(self)       -- optional; runs at once when the script loads
    Events.graze:connect(function(shot, x, y) end) -- what happens on the stage arrives as signals
  end,
  mainLoop = function(self)         -- optional; the script's first task
    task.wait(60)
    Stage.closeStage()
  end,
}
```

Header keys (`--@key value`): `kind` (`stage`, `single`, `plural`, `package`, `player`), `title`, `text`, `image`, `id`,
`replayName`, `background`, `system`, `customHud`, `players`, and `stage false` for a script that is not a stage (a package,
for example). A file with no `--@kind` is a library: it can be `require`d but not started. Scripts are never run to build the
script list; only their headers are read.

## Kinds of script

| `--@kind` | what it is | how it runs |
| --- | --- | --- |
| `single` | one boss step: an attack or a spell card | a file that returns a class with `new()`, best declared as data (`BossStep.define(base, { life = 300, timer = 60, bonus = 30000 })`): the boss scene makes the boss as `self.boss`, reads the step's values, then runs `initialize` and `mainLoop` |
| `plural` | several steps in one boss fight | a table whose `mainLoop` plays `BossScene.fight { step, step }` (see `script/ExRumia/ExRumiaPlural.lua`) |
| `stage` | a stage timeline | a table with `mainLoop`; plays boss fights as scenes (`Scene.start(Plural.fight)`, see below), ends with `Stage.closeStage()` |
| `package` | a whole game: title, stages, menus | a table with `mainLoop`, `--@stage false`; plays stages with `Stages.start` |
| `player` | a player character | a module returning a table with `new()`; the object it makes has `create()` (where it connects to the events it follows) and `run()` |

A stage run from the script list also gets the pause menu on the pause key (Esc): resume, stop (back to the script list) or start again; a stage a package starts with `Stages.start` is paused by the package itself (see `Pause` below). Every stage gets the default player, the HUD and the ice-mountain background unless the script names others (`--@players`,
`--@background`, `--@system`, `--@customHud`). A stage ends when its script has no task left, or at `Stage.closeStage()`, or when the
player is out of lives; 300 frames after that the end screen follows.

## Events

What happens on the stage (the old `@Event`) arrives as **signals** in `@std/events`: `shotDeleted(effect, shotDataId, x, y)`,
`playerShotDeleted(shot, shotDataId, hitObject, x, y)`, `graze(shot, x, y)`, `playerHit(hitObject)`, `playerShootdown()`,
`playerRebirth()`, `playerSpell()`, `itemGet(item, type, x, y)`, `itemCollect(item, type, collectType, parameter)`,
`itemCancel(item, type, cancelType)`. Any script can listen, and a task can wait for one. Connect in `initialize` (a player, in
`create()`): every connection is dropped when a stage starts. Events are drained once a frame before the scripts' tasks, so an object
an event names may already be deleted. There are no `on<Event>` handler methods any more.

```lua
local Events = require("@std/events")
local Flow = require("@std/flow")

Events.graze:connect(function(shot, x, y) grazes += 1 end, boss) -- ends by itself once the boss is deleted
local by = Flow.await(Events.playerHit)                            -- the next hit, and what hit
```

`@std/signal` makes signals of your own (`Signal.new()`, `:connect(fn, owner)`, `:once`, `:fire(...)`, `connection:disconnect()`).
A listener that errors is logged and the others still run. A signal of your own is also how scripts tell each other things (the
old `NotifyEvent`): share it through a module both `require`.

## Coordinates and drawing order

The playfield (`Stage.frame()`, 384 x 448 pixels by default) has its origin at its top left, y running down; angles are degrees,
0 pointing right and increasing clockwise.

Objects are drawn on **named draw layers** (`@std/layers`), not by numbers: `Objects.Sprite2D.new { drawLayer = "effects" }`. Each
name says which space it is in, whether the 2D camera moves it, and where it sits among the other names of its space. The spaces are
drawn in this order:

- `background`, behind the stage frame, in screen pixels: `backdrop`, `panel`, `panel.text`;
- `frame`, the stage frame, in its own pixels: `background` .. `background.top` (the stage background), `player` and `magiccircle`,
  `enemies` and `items`, `bullets`, `effects`, `effects.top` (all moved by the 2D camera), then `hud`, `hud.top`, which stay put;
- `screen`, over everything, in screen pixels: `overlay`, `menu`, `menu.highlight`, `transition`.

Objects on the same name are drawn in the order they were made. A game adds its own names next to these:
`Layers.define("bomb", { above = "bullets" })`, or `Layers.define("cutin", { below = "hud", camera = false })` for one the 2D camera
leaves alone. Defining a name again the same way does nothing, so every script that uses a name may define it. `Layers.describe(name)`
gives its space and camera flag, `Layers.isBelow(a, b)` the order.

The functions that work on several layers at once take a **range**: one name, `{ from = "player" }` (to the top of its space),
`{ from = "background", to = "background.top" }`, or `{ space = "frame" }` - `RenderTexture.render(target, range)`,
`RenderTexture.setVisible(range, false)` and `RenderTexture.showAll()`. `Stage.setShotDrawLayers(shots, items)` moves the shots and
items made from then on to other frame names.

### Sprite animations

A sprite's poses are an asset: a text file of frames, clips and rules. `boss:animate(script.directory() .. "ExRumia.anim")` attaches
one to an enemy, the player or a 2D sprite object (and sets its texture); from then on the script only sets values,
`boss.anim.concentrate = true`, and the stage shows the right frame by itself. `boss.anim:isPlaying("left")` tells which clip shows,
and `boss:stopAnimating()` leaves the frame as it is.

```
# ExRumia.anim
texture ExRumia.png                     # relative to this file
frame calm    1 1 64 64                 # left top right bottom, in texture pixels
frame stand   64 1 127 64
frame left    128 1 191 64
frame right   192 1 255 64
clip  stand   stand                     # a clip: its frames in order
clip  spin    a b c rate 6              # each frame shown 6 frames (default 1); loops, unless `once`
when speed == 0 and spell and not concentrate -> calm    # rules, tried in order: the first that holds picks the clip
when speed == 0 -> stand
when vx > 0 -> right
when vx < 0 -> left
```

- A condition is `name op number` (`==`, `!=`, `<`, `>`, `<=`, `>=`), `name` (not 0) or `not name` (0), joined by `and`. The object's
  movement gives `speed`, `angle` (degrees), `vx` and `vy`, and the player's keys give `key.left`, `key.right`, `key.up`, `key.down`,
  `key.shot`, `key.bomb` and `key.focus` (1 while pressed or held); every other name is a value the script sets (0 until set).
- When no rule holds the clip stays as it is; before any has held, it is the first clip. A clip that changes starts from its first frame,
  and the sprite is centred on its frame.
- The stage picks the frame once a frame, after everything has moved; it only changes what is drawn, so replays are unaffected. A
  malformed file is refused with its line number (logged).

### Players from parts

A player script is configured from parts rather than written as one state machine (see `player/default_player/RumiaPlayer.lua`):

- **Input actions** (`@std/actions`): `Actions.down("shot")` (pressed or held), `pressed`, `held`, `released`, `free`, and
  `Actions.state(name)` (an `Enums.KeyState`), by name instead of by key. The menu keys are actions too (`ok`, `cancel`, `pause`, `up`
  ...). `Actions.keys.focus` is the virtual key behind an action; a game may point it elsewhere. Replays record the keys, so actions
  replay too.
- **Its sprite** is an animation: `player:animate(DIR .. "Rumia.anim")` with rules such as `when key.left -> left`.
- **The shot controller** (`@std/playerparts`): `Parts.burst{ period = 5, length = 30, offsetY = -16, unfocused = {...}, focused =
  {...} }` fires a burst of `length` frames, a volley every `period`, on a press of shot (a tap still fires a whole burst; holding
  starts the next one right after). Each volley lists player shots `{ speed, angle, damage, penetration, graphic }`, fired in order.
  `onFocusedBurst` and `onUnfocused` hook what else happens (the default player's homing shot). Run it as a task:
  `task.spawn(burst.run, burst, player)`. `Parts.movement(player, { speed = 4, focused = 1.6 })` sets the speeds.
- **The bomb is a scene**: `Scene.start(self.bomb, self)` from `Events.playerSpell`; the tasks it starts are its own and end with it.
- **Hit, shootdown and rebirth** are signals too: `Events.playerHit:connect(...)` in `create()`. The stage drops every connection when
  it starts, so a player connects in `create()`, after that.

## Firing bullets

A pattern is described once and fired in **one native call**, however many bullets it makes. A description has a **style** (how the
bullet looks), a **shape** (how many bullets, at which angles) and a **motion** (how each moves):

```lua
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Rng = require("@std/rng")
local Style = require("@std/style")

local RING = Shape.ring{ n = 24 }
local SLOW_THEN_AIM = Motion.accel{ speed = 5, accel = -0.1, max = 1 }
  :after(60, Motion.change{ speed = 3, angle = 0, aim = true })

Shot.fire(x, y, { style = DS.RICE_S_BLUE, delay = 30, shape = RING, motion = SLOW_THEN_AIM })
```

| part | values |
| --- | --- |
| style | a graphic id (`DS.RICE_S_BLUE`), or `Style.new{ graphic = ..., delay = ... }`; `delay` in the description replaces the style's |
| shape | `Shape.single{}` (the default), `Shape.ring{ n }`, `Shape.spread{ n, arc }`; each also takes `angle`, `radius` (start that far out) and `stack`/`stackSpeed` (copies of each bullet, each faster) |
| motion | `Motion.linear{ speed, angle }`, `Motion.accel{ speed, angle, accel, max, spin }`; `aim = true` measures the angle from the line to the player |
| later | `motion:after(frames, m)`: a `linear` there zeroes everything else, an `accel` sets all five numbers, `Motion.change{...}` only what it gives (with `aim`, relative to the player at that moment) |

Any number of a motion may be `Rng.range(a, b)` or `Rng.angle()`: **each bullet draws its own** from the stage's random generator when
it is fired (speed, then angle, then the rest, bullet by bullet in shape order), so replays stay the same. A description moves its
shots as the old `CreateShotA1` / `A2` and `ObjMove_AddPatternA1..A5` did with the same numbers; those calls are gone.

`Shot.fire` returns the shots it made (fewer at the shot cap). `Shot.fireOne` returns one shot, never nil: at the cap it is a dead
shot that is deleted and on which every call does nothing.

An **emitter** fires a description from an object on its own, natively, for as long as the object exists:

```lua
local ball = Shot.fireOne(x, y, { style = DS.BALL_L_BLUE, motion = Motion.linear{ speed = 2, angle = 90 } })
ball:emit{ every = 1, times = 300, style = DS.BALL_S_BLUE,
           motion = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() } }
```

`every` is the frames between fires (default 1) and `times` how many (default: until stopped). The first fire is in the same frame,
right after the scripts, from where the object is then: where a task firing from it would have. `emitter:stop()`,
`emitter:isActive()`, and `Flow.await(emitter)` waits for it. An emitter counts as work of the task that made it: a script or boss
step is not over while one of its emitters still fires.

## Hit areas

Collision shapes are circles, lasers (flat-ended lines), and rectangles and capsules. A **rectangle** is given by its centre,
width, height, the angle its width runs along (0 by default) and a corner radius that rounds the corners within that size. A
**capsule** is everything within a radius of a segment. `--show-hitboxes` (or `Stage.setHitboxDisplay(true)`) draws them all.

| Whose | Circle | Rectangle and capsule | How long they last |
|---|---|---|---|
| Shot | `setHitCircle`, `addHitCircle` | `setHitRect`, `addHitRect`, `setHitCapsule`, `addHitCapsule` | until changed |
| Enemy, attached | `enemy:collider{...}` with `Collider.circle` | `Collider.rect`, `Collider.capsule` | as long as the enemy |
| Bomb (`SpellArea`) | `setCircle` | `setRect`, `setCapsule` | one frame |

- A script's own hit areas on a shot are offsets **in stage coordinates** and do not turn with the shot. `set...` replaces every
  one the script gave before and `add...` adds one; either way the graphic's own hit areas are no longer used. On a laser they
  replace its line (straight) or its path (loose and curved), and the offsets are from the laser's position: its base for a
  straight laser, its head for a loose or curved one. Each area that touches is a hit of its own.
- Enemy shapes move with the enemy but do not turn; attach them again to turn one.
- `enemy:collider{...}` (`@std/collider`) attaches an enemy's shapes once and says what each one meets: `hurtbox` the player's
  shots and bombs, `body` the player, `both` either. Each is a shape or a list; offsets are from the enemy. It replaces every
  shape attached before, so there is nothing to register again every frame:
  `boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }`.
- The player's hit area is a circle: `player:collider{ hitbox = Collider.circle(1), graze = 20 }`.
- A rectangle without a width or a height, or a capsule without a radius, hits nothing.
- Shapes are tested once a frame, so something that moves farther than the two shapes' size in a frame can pass through.

### In a shot sheet

Beside `collision = (radius)` or `collision = (radius, x, y)`, a `ShotData` block can have any number of:

```
collision_capsule = (radius, x1, y1, x2, y2)
collision_rect    = (width, height)
collision_rect    = (width, height, x, y, angle, cornerRadius)   // angle and cornerRadius may be left out
```

These **turn with the graphic**. Their coordinates are those of `collision`, as in ph3: from the graphic's centre as it is drawn
in the sheet, **x to its right and y toward its top** (so a blade pointing up reaches toward positive y), and angles (in
degrees) turn from right toward the top. A block that gives any hit area gets no default circle.

## Tasks

Everything a script does over time runs in tasks, which are coroutines advanced once per frame in the order they started:

| call | meaning |
| --- | --- |
| `task.spawn(f, ...)` | a new task; it first runs next frame. Returns the task: `t:cancel()`, `t:isDone()` |
| `obj:spawn(f, ...)` | a task that **belongs to** a stage object: it ends at the wait it is in once the object is deleted |
| `obj:ownTask()` | the running task belongs to the object from here on (ends here if it is already gone) |
| `task.wait(n)` | wait `n` frames (default 1); works at any call depth inside a task |
| `yield()` | same as `task.wait(1)` |
| `script.close()` | end this script |
| `script.directory()` | the folder of this script file, ending in `/` |
| `task.newGroup()`, `groupSpawn`, `groupTick`, `groupCount`, `groupStop`, `groupDestroy` | groups of tasks with their own lifetime (a boss step, a child script) |

A script is over when its main loop and every task it started have finished. An error in a task is logged with a traceback and
only that task ends.

A task spawned by a task that belongs to an object belongs to it too, so a boss's attack and the shot tasks it starts all end with
the boss: no `while not boss.isDeleted do` loops, no `if shot.isDeleted then break end`.

```lua
boss:spawn(function()
  while true do        -- ends with the boss
    fireRing()
    task.wait(30)
  end
end)
```

### Waiting for things

`@std/flow` waits, inside a task, for any **waitable**: a number of frames, a task (until it ends), a signal (its next fire), a
function (until it returns true) or a table with `poll()` (`boss.deleted`, `enemy.defeated`).

| call | meaning |
| --- | --- |
| `Flow.await(w)` | wait for `w`; returns its values (a signal's) |
| `Flow.race(a, b, ...)` | wait for the first; returns its position and values. Tasks among the others are cancelled |
| `Flow.all(a, b, ...)` | wait for every one |
| `Flow.run(f, ...)` | run `f` as a task and wait for it |

`obj:moveTo(x, y, frames)` returns `frames`, so `Flow.await(boss:moveTo(cx, 60, 60))` waits for the move. Any other path is a
[motion](#firing-bullets) given with `obj:move(motion)`: it replaces how the object moved (and any changes still to come), starts at
once and returns the frames until its last change, so `task.wait(enemy:move(Motion.linear{ speed = 2, angle = 90 }:after(60,
Motion.linear{ speed = 0 })))` flies down for a second, stops and goes on. An enemy moves by it exactly as a bullet fired with it.

## Modules

`require("name")` finds a file under the game folder, `require("./name")` is relative to the requiring script, and
`require("@std/name")` is the bundled library in `script/stdlib` (`types`, `enums`, `stage`, `player`, `shot`, `enemy`,
`objects`, `script`, `stages`, `replayfiles`, `replayscenes`, `textmenu`, `sound`, `patternshot`, `rendertexture`, ...). A path can never leave the game folder.

## Determinism

A replay stores only the keys pressed, so a stage must play out the same every time:

- `math.random` is removed. Use `Stage.rand` / `Stage.randInt`, which draw from the stage's seeded generator.
- Luau numbers are doubles. Where a port of float code must round like it, use `math.fround(x)`.
- Don't read the clock or other outside state to decide what happens in a stage.

While a replay plays back, a script's own file writes are refused (reads still work).

A replay also notes, per stage, each bullet program its bullets ran (the file and a hash of its compiled code). If a program file
changed since, the replay would drift, so it is refused: the stage does not start, and the reason (program and stage) is logged and
shown. `file:checkPrograms()` asks first (nil, or why not), for a replay menu to refuse at load. `--replay-ignore-program-hash`
plays such a replay anyway, with a warning that it may drift. Inline programs (`Program.source`) can only be checked as bullets are
bound to them: a changed one is a warning, not a refusal.

## Files

What a script may do on disk is decided by the game's `th_dnh.def`, never by the script:

```toml
[scripting]
fileAccess = "sandbox"   # or "game" or "full"
```

| level | reads | writes |
| --- | --- | --- |
| `sandbox` (default, also used if the value is misspelled) | the game folder | only the engine's own saves in `save/` |
| `game` | the game folder | the game folder, except `th_dnh.def`, `config.dat`, executables, libraries and `script/stdlib` |
| `full` | anywhere you can | anywhere you can (a warning is logged at start-up; only run scripts you trust) |

Scripts use `fs.read/write/append/exists/stat/list/mkdir/remove/rename` and `io.open` (with `read`, `write`, `lines`,
`seek`, `flush`, `close`). Failures come back as `nil, message`, not as errors.

Paths are plain strings, relative to the game folder. `@std/path` joins, splits and tidies them (`Path.join`, `Path.directory`,
`Path.name`, `Path.stem`, `Path.extension`, `Path.normalize`, `Path.relative`), makes one relative to the running script
(`Path.fromScript`) and lists a folder (`Path.listFiles`, `Path.listDirectories`).

## Limits

A script that runs away is stopped instead of freezing the game; only its task ends, with an error in the log.

```toml
[scripting]
memoryLimitMB = 512            # everything the scripts allocate; 0 = no limit
instructionBudget = 20000000   # function calls and loop turns per task per frame; 0 = no limit
```

The budget counts steps, not time, so a script stops at the same place on every machine.

## Scenes

A game is one tree of scenes: a package plays a title screen, then stages; a stage plays boss fights; a boss fight plays its steps.
A scene is a function run on tasks of its own (`@std/scene`); it ends with what the function returns:

```lua
local Scene = require("@std/scene")
local choice = Scene.play(titleScreen)          -- runs it and waits: returns what titleScreen returned
local fight = Scene.start(BossScene.fight, { Attack.new(), Spell.new() })
local results = Flow.await(fight)               -- one { step, spell, captured, bonus } per step
```

- The function runs as the first task of the scene's own task group, and every task it spawns belongs to the scene: the scene is over
  once the function has returned **and** those tasks have ended. `scene:close()`, or ending the task that started it, stops them all
  at once.
- A scene started this frame first runs next frame, like a spawned task; the task that started it, running earlier in the frame, sees it
  end in the frame after the scene's last task ends (`scene:isDone()` in that frame, from tasks after the scene's).
- A scene is a waitable: `Flow.await(scene)` returns its results, `Flow.race` closes a scene that loses. So is a stage run
  (`Flow.await(run)` gives its `Enums.StageResult`), and `Stages.play(path, options)` plays a stage to its end.
- `BossScene.fight(steps)` plays a boss fight in the running task and returns how each step ended. `BossStep.define(base, data)`
  declares a step as data: `title`, `life` (or `lives`), `timer` (seconds), `bonus`, `spell`, `lastSpell`, `durable`,
  `requireAllDown`, `directory`; an unknown name is an error.

## Playing stages from a package

A package is not a stage itself; it starts stages when it needs them (`--@kind package`, `--@stage false`):

```lua
local Stages = require("@std/stages")
local Replay = require("@std/replayfiles")

local recording = Replay.newStage()
local run = Stages.start(script.directory() .. "MyStage.lua", { replay = recording })
while not run:isFinished() do yield() end
if run:result() == Enums.StageResult.Cleared then ... end
```

`Stages.start(path, {player=, replay=})` returns a run with `isFinished()`, `result()`, `terminate()`, `setPaused()`, `isPaused()`,
`isReplay()` and `playerReplayName()`. One stage runs at a time. `replayfiles` makes, saves, lists and loads replay files
(`Replay.newFile`, `file:addStage`, `file:save(store, slot, name)`, `Replay.list(store)`, `file:stage(n)`), and `replayscenes`
has ready-made screens: `ReplayScenes.save(store, background, file)` (slot, then name) and `ReplayScenes.select(store, background)`.
`textmenu` provides the engine's own menu look (`TextMenu.new`, `menu:update()`, `DirectionPad`).

`pause` is the engine's pause screen: freeze the run, show it, unfreeze.

```lua
run:setPaused(true)
local choice = Pause.run()        -- "resume", "end" or "retry"
if choice == "resume" then run:setPaused(false) else run:terminate() end
```

A run that plays a replay cannot be paused. `transition` fades the previous scene's picture out over the next one: call
`Transition.fade()` (or `Transition.fade(step)`, alpha lost per frame, default 16) in the same frame the next scene is started.
`Transition.capture()` only keeps the picture, and a sprite can show it with `sprite:setTexture(Transition.TEXTURE)`.

## Samples and the starter template

`script/sample/` holds the ported ph3sx samples (`SampleA01`-`A03` basic shots, `SampleB01`-`B04` pattern shots with transforms and
lasers, `SampleE01`-`E02` render-to-texture effects: a motion blur and a wavering distortion, `SampleRB01`-`RB03` sprites and sprite lists, `SampleRC01`-`RC03` particle lists, the second with a shader of its own: `SampleRC02.glsl`, `SamplePS01`-`PS03` pixel shaders and `SampleVS01`-`VS03` vertex shaders: the `.glsl` files beside them), and `script/hello/HelloSprite.lua` is
the smallest script that draws something. They are written one file per script, with the shared boss in `sample/SampleBoss.lua`.
`template/` has two starter scripts (`MyAttack.lua`, a boss attack, and `MyStage.lua`, a stage): copy one under `script/` and edit it.

`patternshot` (the old ObjPatternShot) and `rendertexture` (render-to-texture, hiding render priorities) are in the library:

```lua
local ring = PatternShot.create()
ring.parent = boss
ring.pattern = PatternShot.Pattern.Ring
ring.graphic = DS.BALL_S_RED
ring:setSpeed(2, 1)
ring:setShotCount(22, 1)
ring:addTransform(PatternShot.Transform.Wait, 20)
ring:fire()

RenderTexture.render(RenderTexture.reserved(0), { space = "frame" }, true)
sprite:setTexture(RenderTexture.reserved(0))
```

## Shaders

An object can be drawn with a shader of your own: a GLSL file (one file for both stages, `#ifdef VERTEX_SHADER` / `#ifdef FRAGMENT_SHADER`,
no `#version` line) that follows the contract at the top of the engine's `Graphics/shaders/sprite2d.glsl` - the samples' `.glsl` files are
good starting points. `@std/shader` loads it and hands it values by the name of its `uniform`s:

```lua
local shader = Shader.load(script.directory() .. "Wave.glsl")
sprite:setShader(shader.path)
shader:setFloat("frame_", t)                    -- uniform float frame_;
shader:setFloats("waveColor_", { 1, 0.1, 0.1 }) -- uniform vec3 waveColor_;
shader:setTexture("textureMask_", "mask.png")   -- uniform sampler2D textureMask_;  (texture unit 1 and up)
```

The values belong to the program: every object drawn with it sees them. For values of one object's own, give it a material
(`@std/material`, Godot's ShaderMaterial): a shader with values of its own, which any number of materials can share:

```lua
local glow = Material.new(script.directory() .. "Glow.glsl")
glow:set("strength", 0.8)             -- a number, boolean, list of numbers, or a texture name; nil = back to the default
glow:setColor("tint", 0xFFFF4040)     -- vec4 from packed ARGB
sprite:setMaterial(glow)
local blue = glow:duplicate()         -- same shader, a copy of the values
blue:setColor("tint", 0xFF4040FF)
boss:setMaterial(blue)                -- shots, items of an item data sheet, enemies and the player too
print(blue:get("strength"))           -- 0.8
```

A value a material does not set is the shader's (`shader:setFloat`), else the one the GLSL source initialises it with
(`uniform float strength = 0.5;`), else zero. Values fill a uniform by its declared type (float, int, bool, uint, vectors, `mat2`-`mat4`
column by column, arrays of them). Objects with different materials are drawn in different batches: share one material between the many
shots that look alike.

To change how a whole range of render priorities looks (what the old
`SetShaderI` did), draw them into a texture with `RenderTexture.render` and show that texture with a sprite that has the shader
(`SamplePS01`, `SamplePS02`).

### The shader language (Godot-style)

A shader file that starts with `shader_type canvas_item;` or `shader_type spatial;` is written the way Godot's are, and the engine
translates it into the GLSL contract above when it loads it. Everything that takes a shader takes such a file: `setShader`,
`Shader.load`, `Material.new`.

```glsl
shader_type canvas_item;
render_mode blend_add;

uniform vec4 tint : source_color = vec4(1.0, 0.5, 0.2, 1.0);
uniform float strength : hint_range(0.0, 1.0) = 0.5;
uniform sampler2D mask;
varying vec2 local;

void vertex() {
    local = VERTEX;
}

void fragment() {
    float wave = sin(UV.y * 20.0 + TIME * 4.0) * strength;
    COLOR = texture(TEXTURE, UV + vec2(wave * 0.01, 0.0)) * tint;
    COLOR.a *= texture(mask, UV).r;
}
```

- `canvas_item` is for everything 2D: sprites, primitives, text, shots, items. `vertex()` gets `VERTEX` (vec2, the object's own space),
  `UV` and `COLOR`; `fragment()` gets `UV`, `COLOR` (the vertex colour already times the texture, as in Godot), `TEXTURE`,
  `TEXTURE_PIXEL_SIZE` and `FRAGCOORD`, and writes `COLOR`.
- `spatial` is for 3D sprites, primitives and meshes. `vertex()` can move `VERTEX` and `NORMAL`; `fragment()` sets `ALBEDO`, `ALPHA`,
  `EMISSION` and `NORMAL`, and the engine then lights the result (its one directional light) and fogs it, as its own 3D shader does.
  Unlike Godot, `ALBEDO` and `ALPHA` start as the vertex colour times the object's texture, so a shader that only adds `EMISSION` keeps
  the object's look, and `VERTEX` and `NORMAL` in `fragment()` are in world space, not view space.
- Both: `TIME`, `MODEL_MATRIX`, `VIEW_MATRIX`, `PROJECTION_MATRIX`, `INV_VIEW_MATRIX`, `CAMERA_POSITION_WORLD`, `PI`, `TAU`, `E`,
  `SCREEN_UV` and `SCREEN_PIXEL_SIZE`.
- Reading the screen (distortion, heat haze, a lens): declare `uniform sampler2D screen_tex : hint_screen_texture;` (Godot 4) or use
  `SCREEN_TEXTURE` (Godot 3), and sample it at `SCREEN_UV`:

  ```glsl
  shader_type canvas_item;
  uniform sampler2D screen_tex : hint_screen_texture;
  void fragment() {
      vec2 wobble = vec2(sin(SCREEN_UV.y * 40.0 + TIME * 6.0), 0.0) * SCREEN_PIXEL_SIZE * 3.0;
      COLOR = vec4(texture(screen_tex, SCREEN_UV + wobble).rgb, 1.0);
  }
  ```

  The picture is what has been drawn so far, copied at the first object of each render priority whose shader reads it: everything
  in lower priorities (and the layers below) is in it, and objects of the same priority share one copy, so they do not see each
  other. Inside a `RenderTexture.render` pass it is that texture's picture so far. Each copy costs one full-screen copy, so give a
  screen-reading shader to a few large objects rather than to many bullets in different priorities. A plain GLSL shader gets the
  same picture by declaring `uniform sampler2D g_ScreenTexture;` (and `g_TargetSize` in `ObjectData` is the screen's size in pixels).
- `render_mode`: `blend_mix`, `blend_add`, `blend_sub`, `blend_mul`, `blend_disabled` (in place of the object's blend mode), `unshaded`;
  for `spatial` also `fog_disabled`, `cull_back`, `cull_front`, `cull_disabled`, `depth_draw_opaque`, `depth_draw_always`,
  `depth_draw_never`, `depth_test_disabled`.
- Uniform hints (`: hint_range(...)`, `: source_color`, `: filter_nearest` ...) are accepted and have no effect yet; defaults (`= 0.5`)
  are kept and are what a material starts from. A uniform the shader never uses is dropped by the GLSL compiler and cannot be set.
- Compile errors name the lines of your file: in `0(12) : error ...` the `0` is your file and `12` its line.
- Not available yet: `light()`, `instance` and `global` uniforms, `hint_depth_texture` and `hint_normal_roughness_texture`, and 3D
  particle lists, which draw instanced and need a hand-written GLSL shader.

## Editor support (completion and type checking)

The game folder ships `types/` and `.vscode/settings.json` for [luau-lsp](https://github.com/JohnnyMorganz/luau-lsp) (VS Code, or any
editor that runs it). Open the game folder (the one with `th_dnh_ph3sx.exe`, or `luau/` in the source tree - not a folder above it, or
the settings are not found), install the *Luau Language Server* extension (`JohnnyMorganz.luau-lsp`), and you get completion, hover
documentation, signatures and type errors for the engine and the standard library. The settings tell it this is not a Roblox project
(`luau-lsp.platform.type = "standard"`; otherwise it loads Roblox's API, whose `task` and other globals clash with the engine's) and
treat `.lua` files as Luau. If another Lua extension (such as sumneko's *Lua*) is installed, disable it for this folder.

What you get:

- `types/engine.d.luau` declares what the engine adds: `task`, `script`, `fs`, `io`, `yield`, `print`, `warn`, `math.fround`.
- `types/native.d.luau` declares the engine's C ABI table `native` (generated from the C++ headers, so it is always current).
- `types/std/*.luau` are typed stubs of the `@std/...` modules: `require("@std/enemy")` completes `Enemy.create`, `boss:moveTo(...)`
  and so on. `script/.luaurc` points the `@std` alias at them (the engine itself still loads `script/stdlib`).

Add `--!strict` as the first line of a script for the strictest checking. `types/examples/` has a small script that checks cleanly.
Classes made with `Class.define` (your own boss steps, for example) are typed loosely, because the editor cannot follow members added
at run time. The `luau_types` test type-checks the bundled scripts against these declarations, so they stay in step with the library.
