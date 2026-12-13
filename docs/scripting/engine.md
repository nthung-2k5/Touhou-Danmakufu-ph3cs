# The engine, for both languages

What a script sees of the engine is the same in C# and in Luau: the playfield, the draw layers, the sprite animation files, the
hit areas, the stage events, the replays and the game folder. This page describes them once; where the two languages spell a name
differently, both are given (C# first). The languages themselves are in [Scripting in C#](csharp/getting-started.md) and
[Scripting in Luau](luau/guide.md).

## The playfield and coordinates

The stage frame (`Stage.Frame` / `Stage.frame()`, 384 x 448 pixels by default; `Stage.FrameWidth`, `FrameHeight` /
`Stage.frameWidth()`, `frameHeight()`) has its origin at its top left, with y running down. Angles are **degrees**, 0 pointing
right and increasing clockwise (toward positive y). The engine's API takes degrees everywhere; the languages' own maths does not
(`Math.Sin` and `math.sin` take radians), so use `MathDeg` (C#) or `@std/deg` (Luau) for the old `sin`, `cos` and `atan2`.

Objects in the frame (shots, enemies, the player, items, and render objects on a frame layer) are in frame pixels. The layers of
the `Background` and `Screen` spaces (below) are in screen pixels, 640 x 480 by default; the mouse is in screen pixels too.

## Draw layers

Objects are drawn on **named draw layers**, not by numbers: `new Sprite2D { DrawLayer = "effects" }` /
`Objects.Sprite2D.new { drawLayer = "effects" }`. Each name says which space it is in (`LayerSpace` / a string), whether the 2D
camera moves it, and where it sits among the other names of its space. The spaces are drawn in this order:

- `Background` (`background` in Luau), behind the stage frame, in screen pixels: `backdrop`, `panel`, `panel.text`;
- `Frame` (`frame`), the stage frame, in its own pixels: `background` .. `background.top` (the stage background), `player` and
  `magiccircle`, `enemies` and `items`, `bullets`, `effects`, `effects.top` (all moved by the 2D camera), then `hud`, `hud.top`,
  which stay put;
- `Screen` (`screen`), over everything, in screen pixels: `overlay`, `menu`, `menu.highlight`, `transition`.

Objects on the same name are drawn in the order they were made; a new object is drawn with the bullets until it gets a name.

A game adds its own names next to these:

| | C# (`Layers`) | Luau (`@std/layers`) |
| --- | --- | --- |
| a name above another | `Layers.Define("bomb", above: "bullets")` | `Layers.define("bomb", { above = "bullets" })` |
| one the 2D camera leaves alone | `Layers.Define("cutin", below: "hud", camera: false)` | `Layers.define("cutin", { below = "hud", camera = false })` |
| its space and camera flag | `Layers.Describe(name)` | `Layers.describe(name)` |
| the order of two names | `Layers.IsBelow(a, b)` | `Layers.isBelow(a, b)` |

Defining a name again the same way does nothing, so every script that uses a name may define it.

The functions that work on several layers at once take a **range**:

| Range | C# (`LayerRange`) | Luau |
| --- | --- | --- |
| one name | `"bullets"` (a string converts) | `"bullets"` |
| from a name to the top of its space | `LayerRange.Between("player", null)` | `{ from = "player" }` |
| from one name to another | `LayerRange.Between("background", "background.top")` | `{ from = "background", to = "background.top" }` |
| a whole space | `LayerRange.All(LayerSpace.Frame)` | `{ space = "frame" }` |

They are `RenderTexture.Render(target, range)`, `RenderTexture.SetVisible(range, false)` and `RenderTexture.ShowAll()` (Luau:
`render`, `setVisible`, `showAll`). `Stage.SetShotDrawLayers(shots, items)` / `Stage.setShotDrawLayers` moves the shots and items
made from then on to other frame names.

## Sprite animations

A sprite's poses are an asset: a text file of frames, clips and rules. Attach one to an enemy, the player or a 2D sprite object
(it also sets the texture); from then on the script only sets values, and the stage shows the right frame by itself.

| | C# | Luau |
| --- | --- | --- |
| attach | `Boss.Animate(ScriptDirectory + "ExRumia.anim")` | `boss:animate(script.directory() .. "ExRumia.anim")` |
| set a value | `Boss.Anim.Set("concentrate", true)`, `Boss.Anim["phase"] = 2` | `boss.anim.concentrate = true`, `boss.anim.phase = 2` |
| which clip shows | `Boss.Anim.IsPlaying("left")` | `boss.anim:isPlaying("left")` |
| stop, leaving the frame as it is | `Boss.StopAnimating()` | `boss:stopAnimating()` |

The file is the same for both languages:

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
  malformed file is refused with its line number (logged), and the call that attaches it returns false.

## Hit areas

Collision shapes are circles, lasers (flat-ended lines), rectangles and capsules. A **rectangle** is given by its centre, width,
height, the angle its width runs along (0 by default) and a corner radius that rounds the corners within that size. A **capsule** is
everything within a radius of a segment. `--show-hitboxes` (or `Stage.setHitboxDisplay(true)` in Luau) draws them all.

| Whose | Circle | Rectangle and capsule | How long they last |
| --- | --- | --- | --- |
| Shot | `SetHitCircle`, `AddHitCircle` / `setHitCircle`, `addHitCircle` | `SetHitRect`, `AddHitRect`, `SetHitCapsule`, `AddHitCapsule` (Luau: the same in camelCase) | until changed |
| Enemy, attached | `enemy.Collider(...)` with `Collider.Circle` / `enemy:collider{...}` with `Collider.circle` | `Collider.Rect`, `Collider.Capsule` / `Collider.rect`, `Collider.capsule` | as long as the enemy |
| Player | `Player.Collider(Collider.Circle(1), graze: 20)` / `player:collider{ hitbox = Collider.circle(1), graze = 20 }` | | as long as the player |
| Bomb (`SpellArea`) | `SetCircle` / `setCircle` | `SetRect`, `SetCapsule` / `setRect`, `setCapsule` | one frame |

- An enemy's shapes are **attached** once and say what each one meets: `hurtbox` the player's shots and bombs, `body` the player,
  `both` either. Each is a shape or a list; offsets are from the enemy. Attaching replaces every shape attached before, so there is
  nothing to register again every frame:
  `Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24))` /
  `boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }`.
- Enemy shapes move with the enemy but do not turn; attach them again to change or turn one. There are no per-frame shapes.
- A script's own hit areas on a shot are offsets **in stage coordinates** and do not turn with the shot. `Set...` replaces every
  one the script gave before and `Add...` adds one; either way the graphic's own hit areas are no longer used. On a laser they
  replace its line (straight) or its path (loose and curved), and the offsets are from the laser's position: its base for a
  straight laser, its head for a loose or curved one. Each area that touches is a hit of its own.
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

## Stage events

What happens on the stage (the old `@Event`) arrives as **signals**: `Events` in C#, `@std/events` in Luau. Any script, the player
or a boss step connects to the ones it cares about, and a task can wait for the next one.

| C# (`Events.`) | Luau (`Events.`) | Value (C#) / arguments (Luau) | Old event | When |
| --- | --- | --- | --- | --- |
| `ShotDeleted` | `shotDeleted` | `(Shot, Effect, ShotDataId, X, Y)` / `(effect, shotDataId, x, y)` | `EV_DELETE_SHOT_IMMEDIATE`, `_FADE`, `_TO_ITEM` | an enemy shot is removed by the game (not by your own delete); a laser reports several, one for each item spot along it |
| `PlayerShotDeleted` | `playerShotDeleted` | `(Shot, ShotDataId, Hit, X, Y)` / `(shot, shotDataId, hitObject, x, y)` | `EV_DELETE_SHOT_PLAYER` | a shot of the player ends; the hit is the enemy or enemy shot it hit, or null / nil |
| `Graze` | `graze` | `(Shot, X, Y)` / `(shot, x, y)` | `EV_GRAZE` | the player grazes a shot (once per shot) |
| `PlayerHit` | `playerHit` | `StgObject?` / `(hitObject)` | `EV_HIT` | the player is hit and the deathbomb window opens; the value is the shot or enemy that did it, or null / nil if unknown |
| `PlayerShootdown` | `playerShootdown` | none | `EV_PLAYER_SHOOTDOWN` | the window ran out and a life is lost |
| `PlayerRebirth` | `playerRebirth` | none | `EV_PLAYER_REBIRTH` | the player is back in play |
| `PlayerSpell` | `playerSpell` | none | `EV_PLAYER_SPELL` | the player bombs |
| `ItemGet` | `itemGet` | `(Item, Type, X, Y)` / `(item, type, x, y)` | `EV_GET_ITEM` | the player touches an item |
| `ItemCollect` | `itemCollect` | `(Item, Type, CollectType, Parameter)` / the same in camelCase | `EV_COLLECT_ITEM` | an item starts flying to the player |
| `ItemCancel` | `itemCancel` | `(Item, Type, CancelType)` / the same in camelCase | `EV_CANCEL_ITEM` | an item is cancelled |
| `PauseEnter`, `PauseLeave` | (none in Luau) | none | `EV_PAUSE_ENTER`, `EV_PAUSE_LEAVE` | the pause menu comes up, and the player carries on (see [Pausing](csharp/the-stage.md#pausing)) |

- Deleting an object yourself raises no event.
- The engine queues these as things happen, and they are fired at the start of the next frame, before any script task runs. A task
  started by a listener first runs on the frame after. So **an object an event names may already be deleted**: a shot that hit the
  player usually is. Check `IsDeleted` / `isDeleted` before relying on one.
- Every connection is dropped when a stage starts, so connect in `Initialize` / `initialize` (a player, in `Create` / `create()`).
- A listener that throws (errors) is logged, and the others still run.
- The boss events (`EV_START_BOSS_SPELL`, `EV_TIMEOUT`, `EV_GAIN_SPELL`, `EV_END_BOSS_STEP`, the `EV_REQUEST_*` answers) belong to
  a boss step, not to the stage: see [What happens in a boss fight](csharp/the-stage.md#what-happens-in-a-boss-fight) for C# and
  [Scenes](luau/guide.md#scenes) for Luau.
- Signals of your own replace `NotifyEvent` and `EV_USER`: `new Signal<T>()` in C#, `Signal.new()` from `@std/signal` in Luau.

## Determinism and replays

A replay stores the seed and the keys pressed, nothing else, so a stage must play out the same every time it is given the same keys:

- Draw random numbers from the stage's seeded generator: `Stage.Rand` / `Stage.RandInt` (C#; `Rng.Range` and `Rng.Angle` in a
  bullet description), `Stage.rand` / `Stage.randInt` (Luau, where `math.random` is removed). `System.Random` in C# is not part of a
  replay.
- Don't read the clock, the keyboard, the mouse or any other outside state to decide what happens in a stage: `Input`'s raw keys
  and mouse, and everything in `GameSystem` / `@std/system`, are **not part of a replay**. Input actions (`Actions`) are, since they
  are the recorded keys. A virtual key of your own is recorded once it is added with `Input.AddReplayTarget` / `Input.addReplayTarget`.
- Where a port of float code must round like it, round to float: C# has `float`, Luau numbers are doubles and have `math.fround(x)`.
- Nothing during the pause menu may change the game: a replay never pauses.

While a replay plays back, a Luau script's own file writes are refused (reads still work).

A replay also notes, per stage, each bullet program its bullets ran (the file and a hash of its compiled code). If a program file
changed since, the replay would drift, so it is refused: the stage does not start, and the reason (program and stage) is logged and
shown. `ReplayStore.CheckPrograms` (C#) or `file:checkPrograms()` (Luau) asks first, for a replay menu to refuse at load.
`--replay-ignore-program-hash` plays such a replay anyway, with a warning that it may drift. Inline programs (`BulletProgram.Source`
/ `Program.source`) can only be checked as bullets are bound to them: a changed one is a warning, not a refusal.

The regression tests play a committed replay of the ExRumia stage in both languages and compare the trace with a golden report:
see [Replays and the regression test](csharp/hosting.md#replays-and-the-regression-test).

## The game folder (`th_dnh.def`)

The folder that holds `th_dnh_ph3sx.exe` is the game folder: `script/` holds the scripts (each in a folder of its own), `script/stdlib`
the Luau library, `data/` the common data files and `replay/` the replays. The script-select screen is for trying scripts out. A finished
game skips it: put a `th_dnh.def` next to the executable that names the package script to run.

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"   # relative to the executable; a package script: a C# .dll or a Luau file with --@kind package

[window]
title = "My Game"
scaling = "bilinear"      # how the frame is scaled to the window: nearest, bilinear, bicubic, integer, sharp-bilinear, lanczos, pixel-art

[input]
mouseControl = "off"     # the mouse steers the player in a stage: off, on or auto-slow (the player's own choice in config.exe wins)

[scripting]
fileAccess = "sandbox"   # what Luau scripts may do on disk: sandbox, game or full
```

With a `package.scriptPath` the executor starts that package at once, has no title menu and no script-select screen, and ends when the
package script closes. A C# package has to be deployed into the game folder first (`dotnet build -t:DanmakufuDeploy`, see
[Getting started with C#](csharp/getting-started.md#run-build-deploy)).

The `[scripting]` keys `fileAccess`, `memoryLimitMB` and `instructionBudget` are for Luau scripts, which run in a sandbox
([Files](luau/guide.md#files), [Limits](luau/guide.md#limits)). A C# script is ordinary .NET code: it reads and writes files with
`System.IO` like any program, and is not limited.

Neither the engine nor its libraries have a stable version number yet: a script is only known to work with the build it was written
against. C# scripts are checked against the version of the scripting API they were built with ([API versions](csharp/getting-started.md#api-versions)).

## Script errors

An error in a script does not stop the game: the task it was raised in ends (or a listener's call is abandoned), and the other tasks
go on.

- **In the engine log**: every error, with the full stack trace (C#) or traceback (Luau) the first time. A C# error that keeps coming
  is then noted at 10, 100, 1000 ... times. The log is the console window, and also `th_dnh_ph3sx.log` beside the executable when
  *Save LogWindow logs to file* is on in the configuration tool. What a script prints (`Console.WriteLine` / `Console.Error.WriteLine`
  in C#, `print` / `warn` in Luau) goes to the log too, not onto the screen.
- **On screen**, for C# scripts and for bullet programs: a panel at the top shows what was running, the exception, and the file and line
  of your code (for C# the line needs the `.pdb` beside the DLL, which a normal build puts there). The same error again counts up
  (`x120`) instead of adding lines. The panel keeps the newest three, goes away 15 seconds after an error was last seen, and stays up if
  the stage ends or the script never started (a C# script that fails to load, or that was built against an API the engine does not
  have, is reported there).
