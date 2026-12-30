--!strict
-- ObjEnemyBossScene and the boss steps it plays.
--
-- A BossStep is one step of a boss fight - what the old language called a Single script run inside the scene: a non-spell attack, a
-- spell card ... The scene asks it for its life, timer and spell data (plain fields), makes the boss Enemy objects for it, then runs
-- its initialize and mainLoop like any script, with tasks of their own. The step ends when its boss(es) are down and the script has
-- deleted them; the scene then moves on.
--
--     local BossStep = require("@std/game/bossscene").BossStep
--     local Attack = Class.define(BossStep)
--     Attack.life = 1500
--     Attack.timerSeconds = 60
--     function Attack:initialize() ... self.boss ... end
local Enemy = require("@std/game/enemy")

--- What a step is: set these as fields of the step's class (or in new/initialize), and define initialize and mainLoop.
export type BossStep = {
  --- The spell card's name, for the HUD and the spell history (nil: none).
  title: string?,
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
  --- Whether the spell card counts as captured, asked when its bosses are down. Define your own for other rules; as it is: in time (a
  --- durable spell may time out), with no bomb and no miss.
  isCaptured: (self: BossStep) -> boolean,
  --- The bonus the spell is worth right now. Define your own for other rules; as it is: spellScore, shrinking with the clock unless
  --- the spell is durable or has no time limit.
  currentBonus: (self: BossStep) -> number,
  --- The step's clock: given the frames that are left, returns how many are left after this frame (fractions count; at 0 the time is
  --- up). Asked every frame while there is time left. Define your own to pause it, or to run it at another speed.
  nextTimer: (self: BossStep, frames: number) -> number,
  initialize: ((self: BossStep) -> ())?,
  mainLoop: ((self: BossStep) -> ())?,
  [string]: any,
}

--- A boss fight: groups of steps played one after the other.
export type BossScene = {
  --- Adds a step to group `group` (0-based). The steps of a group are played one after the other, then the next group.
  add: (self: BossScene, group: number, step: BossStep) -> (),
  --- fn is called when: "spellStarted" a spell card begins; "timeout" the timer ran out (the bosses' life has just been set to 0);
  --- "spellGained" a spell card was captured (the argument is the bonus); "stepEnded" the active step ended and the next one is about to start.
  connect: (self: BossScene, event: string, fn: (...any) -> ()) -> (),
  disconnect: (self: BossScene, event: string, fn: (...any) -> ()) -> (),
  isActive: (self: BossScene) -> boolean,
  isSpell: (self: BossScene) -> boolean,
  --- Whether the active step's time is up. Never true for a step without a time limit.
  isTimedOut: (self: BossScene) -> boolean,
  --- How often the player was shot down, and bombed, during the active step.
  shootdownCount: (self: BossScene) -> number,
  bombCount: (self: BossScene) -> number,
  --- What is left of the active step's time, and what it began with, in frames (0: no time limit).
  timerFrames: (self: BossScene) -> number,
  originalTimerFrames: (self: BossScene) -> number,
  --- The bonus the spell is worth right now (the step's currentBonus), in whole points.
  spellScore: (self: BossScene) -> number,
  --- Sets what is left of the active step's time, in frames (ObjEnemyBossScene_SetSpellTimer).
  setTimer: (self: BossScene, frames: number) -> (),
  --- Runs the whole fight; ends once every step has been played and all their tasks have finished. Run it as a task.
  run: (self: BossScene) -> (),
  [string]: any,
}

--- A step's values, by the names BossStep.define takes them under (`timer` is in seconds).
export type StepData = {
  title: string?,
  life: number?,
  lives: { number }?,
  timer: number?,
  spell: boolean?,
  bonus: number?,
  lastSpell: boolean?,
  durable: boolean?,
  requireAllDown: boolean?,
  directory: string?,
}

--- How a step of a fight ended (BossScene.fight returns one per step).
export type StepResult = {
  step: BossStep,
  --- Was it a spell card?
  spell: boolean,
  --- Was the spell card captured?
  captured: boolean,
  --- What capturing it added to the score (0 when not captured).
  bonus: number,
}

local BossStep = {} :: {
  new: () -> BossStep,
  --- A step declared as data: a class built on `base` (BossStep when left out) with those values, and a new() that makes one.
  ---
  ---     local MidnightReverie = BossStep.define(ExRumiaStep, { title = "Midnight Reverie", life = 300, timer = 60, bonus = 30000 })
  define: ((base: any, data: StepData) -> any) & ((data: StepData) -> any),
  [string]: any,
}

local BossScene = {} :: {
  new: () -> BossScene,
  current: BossScene?,
  --- Plays a boss fight of `steps`, one after the other, in the running task (as a scene: Scene.play(BossScene.fight, steps)), and
  --- returns how each step ended, in order.
  fight: (steps: { BossStep }) -> { StepResult },
}

return { BossStep = BossStep, BossScene = BossScene }
