--!strict
-- The heads-up display of a package: one HUD that stays on screen while the package swaps stages. Put it in the table the package's file
-- returns, as `hud`; the engine makes it, updates it every frame after the stage, shows it while a stage plays or is held, and hides it
-- otherwise. (A stage of a package without one, or run on its own, gets the default HUD for as long as it lasts.)
--
--     local Hud = require("@std/ui/hud")
--     local MyHud = Hud.define(Hud.Default)        -- the default HUD with a panel of its own
--
--     function MyHud:createPanel()
--       self.text = Objects.Text.new { drawLayer = "panel.text", position = Types.vec3(428, 48, 0) }
--     end
--
--     function MyHud:updatePanel(state)
--       self.text.content = "Score " .. state.score
--     end
--
--     return { hud = MyHud.new(), mainLoop = function() ... end }
--
-- What a HUD makes in its functions belongs to it: no stage's end takes it away. Make objects there, not in new(). A HUD only shows:
-- changing the stage from it, or using the stage's random numbers, would make replays drift.
--
-- Errors: spawn raises an error in new(): start tasks from create() on.
local BossScene = require("@std/game/bossscene")
local Types = require("@std/core/types")

--- What there is to show, as it is now. Between two stages it keeps the last numbers, without the boss.
export type HudState = {
  score: number,
  graze: number,
  point: number,
  --- Lives left (below 0 once the player is out).
  life: number,
  --- Bombs left.
  spell: number,
  power: number,
  --- The boss fight that is running, or nil: its life, timer and steps.
  boss: BossScene.BossScene?,
  --- The stage has ended and is held on screen (holdWhenOver).
  isHeld: boolean,
  --- The package has paused the stage.
  isPaused: boolean,
}

--- A HUD. Every function is yours to define, and may be left out.
export type Hud = {
  --- False hides the whole HUD, whatever its objects say.
  visible: boolean,
  --- Called once, before the first update: make the objects here.
  create: (self: Hud) -> (),
  --- Called when a stage has started. The listeners of @std/game/events are gone by then: connect them here.
  stageStarted: (self: Hud) -> (),
  --- Called every frame, after the stage, also while it is held or paused.
  update: (self: Hud, state: HudState) -> (),
  --- task.spawn for a task of the HUD: it goes on from stage to stage, also when a stage's event started it. Returns the task.
  spawn: (self: Hud, fn: (...any) -> (), ...any) -> Types.Task,
  [string]: any,
}

--- The engine's own HUD: the frame artwork and the Score / Graze / Player / Spell counters (the panel), and the boss life bar, timer and
--- spell-bonus text (the boss part). Replace the one or the other.
export type DefaultHud = Hud & {
  createPanel: (self: DefaultHud) -> (),
  updatePanel: (self: DefaultHud, state: HudState) -> (),
  createBoss: (self: DefaultHud) -> (),
  updateBoss: (self: DefaultHud, state: HudState) -> (),
  --- A spell card was captured, for `bonus` points: shows the bonus.
  spellGained: (self: DefaultHud, bonus: number) -> (),
}

local Hud = {}

--- The default HUD, as a class: `hud = Hud.Default.new()` keeps it on screen from stage to stage, `Hud.define(Hud.Default)` changes parts.
Hud.Default = {} :: { new: () -> DefaultHud, [string]: any }

--- A HUD class built on `base` (one that draws nothing when left out), with a new() that makes one. (Typed loosely: the editor cannot
--- follow the functions added to it.)
function Hud.define(base: any?): any return nil :: any end

return Hud
