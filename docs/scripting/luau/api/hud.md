# @std/ui/hud

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/ui/hud")`

The heads-up display of a package: one HUD that stays on screen while the package swaps stages. Put it in the table the package's file
returns, as `hud`; the engine makes it, updates it every frame after the stage, shows it while a stage plays or is held, and hides it
otherwise. (A stage of a package without one, or run on its own, gets the default HUD for as long as it lasts.)

```lua
local Hud = require("@std/ui/hud")
local MyHud = Hud.define(Hud.Default)        -- the default HUD with a panel of its own

function MyHud:createPanel()
  self.text = Objects.Text.new { drawLayer = "panel.text", position = Types.vec3(428, 48, 0) }
end

function MyHud:updatePanel(state)
  self.text.content = "Score " .. state.score
end

return { hud = MyHud.new(), mainLoop = function() ... end }
```

What a HUD makes in its functions belongs to it: no stage's end takes it away. Make objects there, not in new(). A HUD only shows:
changing the stage from it, or using the stage's random numbers, would make replays drift.

Errors: spawn raises an error in new(): start tasks from create() on.

## Functions

- `Hud.define(base: any?): any` - A HUD class built on `base` (one that draws nothing when left out), with a new() that makes one. (Typed loosely: the editor cannot follow the functions added to it.)

## Type `HudState`

What there is to show, as it is now. Between two stages it keeps the last numbers, without the boss.

| field | type | |
| --- | --- | --- |
| `score` | `number` |  |
| `graze` | `number` |  |
| `point` | `number` |  |
| `life` | `number` | Lives left (below 0 once the player is out). |
| `spell` | `number` | Bombs left. |
| `power` | `number` |  |
| `boss` | `BossScene.BossScene?` | The boss fight that is running, or nil: its life, timer and steps. |
| `isHeld` | `boolean` | The stage has ended and is held on screen (holdWhenOver). |
| `isPaused` | `boolean` | The package has paused the stage. |

## Type `Hud`

A HUD. Every function is yours to define, and may be left out.

| field | type | |
| --- | --- | --- |
| `visible` | `boolean` | False hides the whole HUD, whatever its objects say. |
| `create` | `(self: Hud) -> ()` | Called once, before the first update: make the objects here. |
| `stageStarted` | `(self: Hud) -> ()` | Called when a stage has started. The listeners of @std/game/events are gone by then: connect them here. |
| `update` | `(self: Hud, state: HudState) -> ()` | Called every frame, after the stage, also while it is held or paused. |
| `spawn` | `(self: Hud, fn: (...any) -> (), ...any) -> Types.Task` | task.spawn for a task of the HUD: it goes on from stage to stage, also when a stage's event started it. Returns the task. |
| `[string]` | `any` |  |

## Type `DefaultHud` (also everything in `Hud`)

The engine's own HUD: the frame artwork and the Score / Graze / Player / Spell counters (the panel), and the boss life bar, timer and
spell-bonus text (the boss part). Replace the one or the other.

| field | type | |
| --- | --- | --- |
| `createPanel` | `(self: DefaultHud) -> ()` |  |
| `updatePanel` | `(self: DefaultHud, state: HudState) -> ()` |  |
| `createBoss` | `(self: DefaultHud) -> ()` |  |
| `updateBoss` | `(self: DefaultHud, state: HudState) -> ()` |  |
| `spellGained` | `(self: DefaultHud, bonus: number) -> ()` | A spell card was captured, for `bonus` points: shows the bonus. |
