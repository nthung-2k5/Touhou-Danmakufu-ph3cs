# Scripting in Luau

Luau scripts are plain `.lua` (or `.luau`) files that the engine loads from source: no SDK, no build step. Edit a file while the
game runs and the stage restarts by itself (the script, the modules it `require`s, and the bundled library are all watched).
Luau is the engine's second scripting language, beside C# ([Getting started with C#](../csharp/getting-started.md)), and the one
that needs no SDK. [Getting started with Luau](getting-started.md) gets a first script running, the [API reference](api/README.md)
lists the standard library, and [porting from .dnh](../porting-from-dnh.md) is the guide for bringing over a script written in the
original Danmakufu language. What Luau and C# share (coordinates, draw layers, `.anim` files, hit areas, the stage events, replays,
`th_dnh.def`) is in [The engine](../engine.md); shaders are in [Shaders](../shaders.md).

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
`replayName`, `background`, `system`, `customHud`, `players`, `hidden`, and `stage false` for a script that is not a stage (a package,
for example). `--@hidden true` keeps a script off the script-select screen, as for a stage that only its package plays: it still runs
when something starts it, and a hidden player is still offered by a stage that names it in `players`.

A file with no `--@kind` is a library: it can be `require`d but not started. Scripts are never run to build the script list; only
their headers are read.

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
`itemCancel(item, type, cancelType)` (the old event of each is in [Stage events](../engine.md#stage-events)). Any script can
listen, and a task can wait for one. Connect in `initialize` (a player, in `create()`): every connection is dropped when a stage
starts. Events are drained once a frame before the scripts' tasks, so an object an event names may already be deleted. There are no
`on<Event>` handler methods any more.

```lua
local Events = require("@std/events")
local Flow = require("@std/flow")

Events.graze:connect(function(shot, x, y) grazes += 1 end, boss) -- ends by itself once the boss is deleted
local by = Flow.await(Events.playerHit)                            -- the next hit, and what hit (a Shot or an Enemy, or nil)

local grazes = Events.graze:stream()                               -- a loop that must see every graze, several a frame included
while true do
  local shot, x, y = Flow.await(grazes)
end
```

The objects are ordinary `Shot`, `Enemy` and `Item` objects: `==` tells whether one is yours, and `shot.handle` is what to use as a
table key (each event makes a new table). Awaiting the signal itself in a loop gives only the first fire of a frame; a stream keeps each
until it is read, and ends with the task that made it (or at `stream:close()`).

`@std/signal` makes signals of your own (`Signal.new()`, `:connect(fn, owner)`, `:once`, `:fire(...)`, `connection:disconnect()`).
The `owner` may be any object, or any table with `isDeleted`.
A listener that errors is logged and the others still run. A signal of your own is also how scripts tell each other things (the
old `NotifyEvent`): share it through a module both `require`.

## Coordinates, draw layers and animations

The playfield (`Stage.frame()`, 384 x 448 pixels by default) has its origin at its top left, y running down; angles are degrees,
0 pointing right and increasing clockwise. Objects are drawn on **named draw layers** (`@std/layers`), not by numbers:
`Objects.Sprite2D.new { drawLayer = "effects" }`, and a game adds its own with `Layers.define("bomb", { above = "bullets" })`. A
sprite's poses can be an animation file: `boss:animate(script.directory() .. "ExRumia.anim")`, then `boss.anim.concentrate = true`.
All three are described for both languages in [The engine](../engine.md): [the playfield](../engine.md#the-playfield-and-coordinates),
[draw layers](../engine.md#draw-layers) and their ranges, and [sprite animations](../engine.md#sprite-animations).

## Players from parts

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

For logic of each bullet's own (homing, splitting, waving) at thousands of bullets, `Shot.fire` takes a `program`: a small program
the engine runs on every bullet, every frame, with no Luau call per bullet ([Bullet programs](../bullet-programs.md)).

## Hit areas

`enemy:collider{...}` (`@std/collider`) attaches an enemy's shapes once: `boss:collider{ hurtbox = Collider.circle(32), body =
Collider.circle(24) }`; the player's is `player:collider{ hitbox = Collider.circle(1), graze = 20 }`, and a shot has `setHitCircle`,
`setHitRect`, `setHitCapsule` and their `add...` forms. What each shape means, how long it lasts, and the `collision_rect` /
`collision_capsule` lines of a shot sheet are in [Hit areas](../engine.md#hit-areas).

## Tasks

Everything a script does over time runs in tasks, which are coroutines advanced once per frame in the order they started:

| call | meaning |
| --- | --- |
| `task.spawn(f, ...)` | a new task; it runs at once up to its first wait, then the caller carries on (from a task, a listener or `initialize` alike). Returns the task, once its first step is done (inside, `task.current()` is the task): `t:cancel()`, `t:isDone()` |
| `t:requestStop()` | asks the task to stop (like C++'s jthread `request_stop`): nothing is cut off. The task reads `task.current():stopRequested()`, or waits for `t:whenStopRequested()`, and ends in its own way; a repeating tween finishes its round |
| `obj:spawn(f, ...)` | a task that **belongs to** an object (an enemy, a shot, a sprite, a text ...): it ends at the wait it is in once the object is deleted |
| `obj:ownTask()` | the running task belongs to the object from here on (ends here if it is already gone) |
| `task.current()` | the running task; `task.spawnFor(task.current(), f, ...)` starts a task that **belongs to** it: it ends once this one has ended |
| `task.spawnFor(owner, f, ...)`, `task.setOwner(owner)` | what `obj:spawn` and `obj:ownTask` use: `owner` is a task, or an object's number; `nil` is nothing (see below) |
| `task.wait(n)` | wait `n` frames (default 1); works at any call depth inside a task |
| `yield()` | same as `task.wait(1)` |
| `script.close()` | end this script |
| `script.directory()` | the folder of this script file, ending in `/` |
| `task.newGroup()`, `groupSpawn`, `groupTick`, `groupCount`, `groupStop`, `groupDestroy` | groups of tasks with their own lifetime (a boss step, a child script) |

A script is over when its main loop and every task it started have finished. An error in a task is logged with a traceback and
only that task ends.

A task spawned by a task that belongs to an object belongs to it too, so a boss's attack and the shot tasks it starts all end with
the boss: no `while not boss.isDeleted do` loops, no `if shot.isDeleted then break end`. A task that animates a sprite can belong to
the sprite in the same way (`title:spawn(pulse)`), so it stops when whatever deleted the sprite did.

```lua
boss:spawn(function()
  while true do        -- ends with the boss
    fireRing()
    task.wait(30)
  end
end)
```

A task can also belong to another task. A helper started with `task.spawnFor(task.current(), aim)` ends at the wait it is in once the
task that started it has ended, whether it ran to its end, was cancelled or lost its own owner; so do the tasks the helper spawns, and a
signal connection given `task.current()` as its owner. Without it, a spawned task is a task of its own and carries on.

```lua
local function attack()
  task.spawnFor(task.current(), aim)   -- stops when attack does
  for i = 1, 5 do fireRing() task.wait(30) end
end
```

A task spawned with `task.spawn` takes the owner of the task that spawns it: the helpers of an attack that belongs to the boss end with
the boss, with nothing to write. For one that should outlive whoever started it, such as a score popup after an enemy dies,
`task.spawnFor(nil, f, ...)` makes it belong to nothing: it runs until it finishes, is cancelled or the script ends, and so do the tasks
it spawns.

```lua
task.spawn(burst)                       -- the boss's, like the attack that spawns it
task.spawnFor(nil, scorePopup, x, y)    -- nobody's: it stays after the boss is gone
```

### Waiting for things

`@std/flow` waits, inside a task, for any **waitable**: a number of frames, a task (until it ends), a signal (its next fire), a
function (until it returns true) or a table with `poll()` (`boss.deleted`, `enemy.defeated`, a file loading in the background).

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

### Loading files in the background

`Texture.loadAsync(path)` and `Sound.preloadAsync(path)` load a file on a worker thread while the game goes on, and return the load, a
waitable that gives whether the file loaded:

```lua
local boss = Texture.loadAsync(script.directory() .. "boss.png")
local music = Sound.preloadAsync(script.directory() .. "theme.ogg")
if not Flow.await(boss) then print("missing, or not a picture: " .. boss.path) end
Flow.all(boss, music)                                   -- then music:succeeded()
```

3D models work the same way: `Objects.Mesh.preloadAsync(path)`, with `Objects.Mesh.preload(path)` to load one at once and
`Objects.Mesh.unload(path)` to let go of it. A model's pictures are loaded with it.

A load is not a task: a race that drops it does not stop it. How many frames it takes differs from run to run, so load before the stage
starts (in the package), or let nothing in the game depend on when it is done; otherwise a replay will not play back the same.

Preloaded files stay in memory when a stage that a package started ends, so a package can load what all its stages need once. Sounds are
let go of by `Sound.unload`, or when the package itself closes; textures and models only by their `unload`. Stage-scoped drawn objects,
stage-scoped sound objects, and stage entities go when the stage resets; package-owned UI (such as a `REPLAY` badge) and package-owned
sound players survive across stages.

Custom fonts shipped with a script (`.ttf`, `.otf`, `.ttc`, including inside archives) can be loaded with
`Objects.Text.loadFont(path, alias)` and selected on any `Objects.Text` via `fontFamily` or `text:trySetFontFamily(name)` (by alias,
OpenType family name, or path). Non-default faces automatically fall back to the engine's default font for missing glyphs.

### Tweens

A tween changes a value from where it is to a target over a number of frames, along an easing curve. `@std/tween` runs it as a task,
`@std/ease` has the curves:

```lua
local Tween = require("@std/tween")
local Ease = require("@std/ease")

local fade = Tween.to(title, { alpha = 0, scale = Types.vec2(2, 2) }, 30, { ease = Ease.outCubic })
Flow.await(fade)                                        -- a task: fade:cancel(), fade:isDone(), Flow.race ...
Tween.play(title, { alpha = 255 }, 20)                  -- in the running task: returns once it is done
Tween.to(title, { scale = Types.vec2(1.1, 1.1) }, 15, { repeats = -1, yoyo = true })      -- a pulse, until the title goes
Tween.to(boss, { alpha = 128, color = Types.rgb(255, 64, 64) }, 30)                      -- a stage object's looks
Tween.value(0, 1, 60, function(v) volume = v end, { ease = Ease.inOutSine })
```

| call | meaning |
| --- | --- |
| `Tween.to(obj, props, frames, options)` | changes the object's properties to `props`, as a task of its own that **belongs to** the object. Returns the task |
| `Tween.play(obj, props, frames, options)` | the same in the running task: returns once it is done (or the object is deleted) |
| `Tween.value(from, to, frames, setter, options)` | calls `setter` with each value (numbers, or tables such as vectors and colours). Returns the task |
| `Tween.playValue(from, to, frames, setter, options)` | the same in the running task |

- Over `frames` frames the value is `from + (to - from) * ease(k / frames)` for k = 1 .. frames, exactly `to` on the last one. The
  first step is made when the tween starts running, which is at once for `play`, and for `to` and `value` too (a task spawned from a
  task runs at once, up to its first wait).
  0 frames or fewer set the target at once.
- `from` is read when the tween starts, so a tween started while another runs carries on from where that one is. A newer tween of
  the same property of the same object takes it over: the older one stops changing it. Cancelling a tween leaves the value where it is.
- Drawn objects (sprites, texts, meshes ...) take any property that holds a number, a vector, a colour or a rectangle (`alpha`,
  `color`, `scale`, `position`, `angle`, `angleZ`, `drawOrder`, `fontColorTop`, `sourceRect` ...); alpha and colours are rounded to
  whole numbers. Stage objects take `alpha`, `color`, `scale` (a number or `{x, y}`) and `angleZ`; they move by `moveTo` and `move`.
- Options: `ease` (a function of t, or an `Enums.LerpType`; linear if left out), `delay` (frames before the first step), `repeats`
  (more times; -1 for ever), `yoyo` (every other time backwards), `from` (a table of starting values), and for `value` `owner` (an
  object the tween belongs to) and `whole` (round to whole numbers).
- The curves: `Ease.linear`, `smooth`, `smoother`, and `in`, `out` and `inOut` of `Quad`, `Cubic`, `Quart`, `Quint`, `Sine`, `Expo`,
  `Circ`, `Back`, `Elastic` and `Bounce` (`Ease.outBack`, `Ease.inOutSine` ...). `Ease.fromLerp(Enums.LerpType.Smooth)` is the
  curve `moveTo` uses for that type. C#'s `Ease` and `Tween` are the same, frame for frame.

## Modules

`require("name")` finds a file under the game folder, `require("./name")` is relative to the requiring script, and
`require("@std/name")` is the bundled library in `script/stdlib` (`types`, `enums`, `stage`, `player`, `shot`, `enemy`,
`objects`, `script`, `stages`, `replayfiles`, `replayscenes`, `textmenu`, `sound`, `patternshot`, `rendertexture`, ...). A path can never leave the game folder.

## Determinism

A replay stores only the keys pressed, so a stage must play out the same every time ([Determinism and
replays](../engine.md#determinism-and-replays) has the rules for both languages and the bullet-program check). For Luau in particular:

- `math.random` is removed. Use `Stage.rand` / `Stage.randInt`, which draw from the stage's seeded generator.
- Luau numbers are doubles. Where a port of float code must round like it, use `math.fround(x)`.
- While a replay plays back, a script's own file writes are refused (reads still work).

## Files

What a script may do on disk is decided by the game's [`th_dnh.def`](../engine.md#the-game-folder-th_dnhdef), never by the script:

```toml
[scripting]
fileAccess = "sandbox"   # or "game" or "full"
```

| level | reads | writes |
| --- | --- | --- |
| `sandbox` (default, also used if the value is misspelled) | the game folder | only common data, in `data/` |
| `game` | the game folder | the game folder, except `th_dnh.def`, `config.dat`, executables, libraries and `script/stdlib` |
| `full` | anywhere you can | anywhere you can (a warning is logged at start-up; only run scripts you trust) |

Scripts use `fs.read/write/append/exists/stat/list/mkdir/remove/rename` and `io.open` (with `read`, `write`, `lines`,
`seek`, `flush`, `close`). Failures come back as `nil, message`, not as errors. They see loose files only, not those packed in an
[archive](../engine.md#archives).

Scores and settings need no extra access: an area of `@std/commondata` saves itself with `area:save()` at every level. The file is
`data/<game>/<area>.dat`, where `<game>` is the name of the folder under `script/` that holds the script you started (a package's stages
save there too); set `CommonData.saveName` to use another name. `area:save(path)` takes a path of your own, which in the sandbox has to be
in `data/`. Older versions saved `data/<saveName>_common_<area>.dat`; `area:load()` still reads such a file while there is no new one.
Nothing can be written, common data included, while a replay plays.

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
- A scene started this frame first runs next frame (unlike a spawned task, which runs at once), as a started script did in the
  original; the task that started it, running earlier in the frame, sees it
  end in the frame after the scene's last task ends (`scene:isDone()` in that frame, from tasks after the scene's).
- A scene is a waitable: `Flow.await(scene)` returns its results, `Flow.race` closes a scene that loses. So is a stage run
  (`Flow.await(run)` gives its `Enums.StageResult`), and `Stages.play(path, options)` plays a stage to its end.
- `BossScene.fight(steps)` plays a boss fight in the running task and returns how each step ended. `BossStep.define(base, data)`
  declares a step as data: `title`, `life` (or `lives`), `timer` (seconds), `bonus`, `spell`, `lastSpell`, `durable`,
  `requireAllDown`, `directory`; an unknown name is an error.
- The engine draws no magic circle under a spell card's boss: that is the script's. `template/` and `script/ExRumia/` have the original's
  in a file of their own, `MagicCircle.lua`, to copy, change or leave out. A step starts it in `initialize` with
  `self.circle = task.spawn(MagicCircle.run, self.scene)` and waits for it (`Flow.await(self.circle)`) before `script.close()`, so that
  its animation is not cut off. For other effects, connect to `spellStarted`, `spellGained` and `stepEnded` of the scene
  (`self.scene:connect("spellStarted", f)`).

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

`Stages.start(path, {player=, replay=, carry=, carryAreas=})` returns a run with `isFinished()`, `result()`, `terminate()`, `setPaused()`, `isPaused()`,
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

A run that plays a replay cannot be paused.

A game over, continue or stage clear screen runs over the frozen stage. Start the stage with `holdWhenOver = true` and it is held
when it ends, instead of being torn down. It keeps its result, but stays frozen on screen with its objects, shots, player and HUD
until `run:close()`. A stage whose player goes out is held at once. A cleared one is held after its 300 frames.

```lua
local run = Stages.start(path, { holdWhenOver = true, replay = recording })
Flow.await(run)
-- (GameOver: the package's own screen)
if run:result() == Enums.StageResult.PlayerDown and GameOver.run() == "continue" and run:continue(3) then
  Flow.await(run)                 -- the same stage goes on from where it stopped, the player back with 3 lives
end
run:close()                       -- now its objects go; starting the next stage also closes a held one
```

`run:continue(lives)` returns false for a stage played back from a replay, or one that did not end with the player out.
`run:isHeld()` and `run:continues()` say where it is. A continue is not recorded: the stage's replay is marked continued, and
`file:save` refuses a file holding it (`file:canSave()` says so first; `ReplayScenes.save` returns false at once).
Every stage starts afresh: score 0, and the lives, bombs and place the player script gives. To go on from the stage before, carry its end over:

```lua
local first = Stages.start(path1, { replay = recording1 })
Flow.await(first)
local second = Stages.start(path2, { replay = recording2, carry = first:endState() })
```

`run:endState()` is a table with `score`, `graze`, `point`, `life`, `spell`, `power`,
`deathbombFrames` and the player's `x` and `y`, as they were when the stage
ended (an error before that). It stays available once the run is closed, so a retry of the second stage carries the same one again. It is
a copy: change it, or write one yourself for a practice mode (`carry = { power = 4 }`; what you leave out is 0, 2 lives, 3 bombs, power 1,
15 frames, and the player script's own starting place). A stage the player lost ends with `life` below 0: set it before carrying that on.

A recording keeps what its stage started with, so it plays back the same, even alone; `carry` is not used then. `recording:score()` goes
on from the score carried in, and `file:addStage` adds only what the stage made to the file's total. Set `x` and `y` to nil
before carrying a state on to start the player in its usual place.

Values of your own that go from stage to stage (a gauge, collected items) live in `@std/commondata`, which outlasts every stage. Name
their areas in `carryAreas`, or a replay would start with whatever they hold when it is played:

```lua
CommonData.area("run"):set("gauge", 0)            -- a new game
local run = Stages.start(path, { replay = recording, carryAreas = { "run" } })
```

A recording keeps the named areas as they are when its stage starts, and playing it back puts them back first (it knows which; they stay
like that afterwards). It is separate from `area:saveToReplay()`, which a stage calls itself.

`Stage.setGameOverDelay(frames)`, called by the stage, keeps it running that long after the player goes out, before it ends or
is held.

`transition` provides two ways to transition smoothly between scenes and stages:

- **Engine-owned freeze-until-ready transitions (recommended for stage swaps)**: `Transition.hold()` captures the last drawn frame
  and holds it at full opacity above all layers, over the whole screen or, with `Transition.hold("frame")`, the playfield only (surviving stage teardown), until `Transition.release(fadeFrames)` fades it
  out over `fadeFrames` frames (`Transition.clear()` cancels immediately). Pass `transition = { fade = 16 }` (or `transition = true`)
  along with `holdWhenOver = true` to `Stages.start(path, options)` to automate this with zero black frames between stages.
- **Sprite-based transitions**: `Transition.fade(step)` (alpha lost per frame, default 16) captures and fades via a sprite on the
  `transition` layer, or `Transition.capture()` keeps the picture under `Transition.TEXTURE` for a custom sprite/shader effect.

### One HUD for every stage

A stage gets the default HUD and loses it when it ends. To keep one on screen from stage to stage, give the package its own: `hud` of
the table its file returns.

```lua
local Hud = require("@std/hud")
local MyHud = Hud.define(Hud.Default)         -- the default HUD with a panel of its own

function MyHud:createPanel()                  -- once
  self.text = Objects.Text.new { drawLayer = "panel.text", position = Types.vec3(428, 48, 0) }
end

function MyHud:updatePanel(state)             -- every frame, after the stage
  self.text.content = "Score " .. state.score
end

return { hud = MyHud.new(), mainLoop = function() ... end }
```

`hud = Hud.Default.new()` keeps the default one. `Hud.define(Hud.Default)` replaces parts of it: the panel (`createPanel`, `updatePanel`)
or the boss's life bar, timer and bonus text (`createBoss`, `updateBoss`, `spellGained`). `Hud.define()` starts from nothing, with
`create` and `update`.

- `state` has `score`, `graze`, `point`, `life`, `spell`, `power`, `boss` (the running boss scene, or nil), `isHeld` and `isPaused`.
- The HUD shows while a stage plays or is held, and hides otherwise. `hud.visible = false` hides it too, and so does a stage with
  `--@customHud true`.
- Make objects in `create` or `createPanel`, not in `new()`: only then do they belong to the HUD.
- `self:spawn(f, ...)` starts a task that goes on from stage to stage. Listeners of `@std/events` go with their stage: connect them in
  `stageStarted`.
- A HUD only shows. Changing the stage from it, or using the stage's random numbers, makes replays drift.
- `hud` is for packages. A stage script that sets it does not start.

While this HUD is on screen, the picture of a `transition` covers only the playfield, so the HUD stays live. `transition = { fade = 16,
area = "screen" }` covers everything, and `area = "frame"` always covers only the playfield.

## Samples and the starter template

`script/sample/` holds the ported ph3sx samples (`SampleA01`-`A03` basic shots, `SampleB01`-`B04` pattern shots with transforms and
lasers, `SampleE01`-`E02` render-to-texture effects: a motion blur and a wavering distortion, `SampleRB01`-`RB03` sprites and sprite lists, `SampleRC01`-`RC03` particle lists, the second with a shader of its own: `SampleRC02.glsl`, `SamplePS01`-`PS03` pixel shaders and `SampleVS01`-`VS03` vertex shaders: the `.glsl` files beside them), and `script/hello/HelloSprite.lua` is
the smallest script that draws something. They are written one file per script, with the shared boss in `sample/SampleBoss.lua`.
`template/` has three starter scripts (`MyAttack.lua`, a boss attack, `MySpell.lua`, a spell card, which needs `MagicCircle.lua` beside
it, and `MyStage.lua`, a stage): copy one under `script/` and edit it.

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

`obj:setShader(path)` draws an object with a shader of your own (GLSL, or the engine's Godot-style shader language),
`Shader.load(path)` (`@std/shader`) sets its values and `Material.new(path)` (`@std/material`) gives one object values of its own.
All of it, with the shader language, is in [Shaders](../shaders.md).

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
