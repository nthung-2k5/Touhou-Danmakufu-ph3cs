--!strict
-- ObjEnemyBossScene and the boss steps it plays.
--
-- A BossStep is one step of a boss fight - what the old language called a Single script run inside the scene: a non-spell attack, a
-- spell card ... The scene asks it for its life, timer and spell data (plain fields), makes the boss Enemy objects for it, then runs
-- its initialize and mainLoop like any script, with tasks of their own. The step ends when its boss(es) are down and the script has
-- deleted them; the scene then moves on.
--
--     local BossStep = require("@std/bossscene").BossStep
--     local Attack = Class.define(BossStep)
--     Attack.life = 1500
--     Attack.timerSeconds = 60
--     function Attack:initialize() ... self.boss ... end
local Enemy = require("@std/enemy")

--- What a step is: set these as fields of the step's class (or in new/initialize), and define initialize and mainLoop.
export type BossStep = {
  --- The life of the boss.
  life: number,
  --- The life of each boss when the step has several (one entry each); {life} when nil.
  lives: { number }?,
  --- Time limit in seconds (0 = none); when it runs out the boss life is set to 0.
  timerSeconds: number,
  isSpell: boolean,
  --- The bonus for capturing the spell card.
  spellScore: number,
  isLastSpell: boolean,
  --- A durable spell keeps its full bonus no matter how long it took.
  isDurable: boolean,
  --- true: every boss must be down to end the step; false: one is enough.
  requireAllDown: boolean,
  --- The folder script.directory() gives inside the step; the scene's own when nil.
  scriptDirectory: string?,
  --- The first boss, made by the scene before initialize runs.
  boss: Enemy.Enemy,
  --- This step is now a spell card (the HUD announces it, the bonus rules apply).
  startSpell: (self: BossStep) -> (),
  initialize: ((self: BossStep) -> ())?,
  mainLoop: ((self: BossStep) -> ())?,
  [string]: any,
}

--- A boss fight: groups of steps played one after the other.
export type BossScene = {
  --- Adds a step to group `group` (0-based). The steps of a group are played one after the other, then the next group.
  add: (self: BossScene, group: number, step: BossStep) -> (),
  --- fn is called when: "spellStarted" a spell card begins; "spellGained" one was captured (the argument is the bonus); "stepEnded"
  --- the active step ended and the next one is about to start.
  connect: (self: BossScene, event: string, fn: (...any) -> ()) -> (),
  disconnect: (self: BossScene, event: string, fn: (...any) -> ()) -> (),
  isActive: (self: BossScene) -> boolean,
  isSpell: (self: BossScene) -> boolean,
  --- Sets what is left of the active step's time, in frames (ObjEnemyBossScene_SetSpellTimer).
  setTimer: (self: BossScene, frames: number) -> (),
  --- Runs the whole fight; ends once every step has been played and all their tasks have finished. Run it as a task.
  run: (self: BossScene) -> (),
  [string]: any,
}

local BossStep = {} :: { new: () -> BossStep, [string]: any }

local BossScene = {} :: { new: () -> BossScene, current: BossScene? }

return { BossStep = BossStep, BossScene = BossScene }
