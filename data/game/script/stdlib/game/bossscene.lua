-- ObjEnemyBossScene and the boss steps it plays.
--
-- A BossStep is one step of a boss fight - what the old language called a Single script run inside the scene: a non-spell attack,
-- a spell card ... The scene asks it for its life, timer and spell data (plain fields, the old EV_REQUEST_* answers), makes the
-- boss Enemy objects for it, then runs its initialize and mainLoop like any script, with tasks of their own. The step ends when
-- its boss(es) are down and the script has deleted them; the scene then moves on.
--
--   local BossStep = require("@std/game/bossscene").BossStep
--   local Attack = Class.define(BossStep)
--   Attack.life = 1500
--   Attack.timerSeconds = 60
--   function Attack:initialize() ... self.boss ... end
--
-- The scene runs the whole fight as one task: task.spawn(scene.run, scene), and ends once every step has been played and all
-- their tasks have finished.
local Class = require("@std/core/class")
local Types = require("@std/core/types")
local State = require("@std/internal/framework_state")
local Stage = require("@std/game/stage")
local Enemy = require("@std/game/enemy")

local StandardFps = 60

-- ---- BossStep ----

local BossStep = Class.define()

BossStep.title = nil           -- the spell card's name, for the HUD and the spell history (nil: none)
BossStep.life = 100           -- EV_REQUEST_LIFE for a single boss
BossStep.lives = nil          -- EV_REQUEST_LIFE when the step has several bosses (one entry each); {life} when nil
BossStep.timerSeconds = 0     -- EV_REQUEST_TIMER: time limit in seconds (0 = none); when it runs out the boss life is set to 0
BossStep.isSpell = false      -- EV_REQUEST_IS_SPELL (a step may also become one later by calling startSpell)
BossStep.spellScore = 0       -- EV_REQUEST_SPELL_SCORE: the bonus for capturing the spell card
BossStep.isLastSpell = false
BossStep.isDurable = false    -- a durable spell keeps its full bonus no matter how long it took
BossStep.requireAllDown = true -- true: every boss must be down to end the step; false: one is enough
BossStep.scriptDirectory = nil -- the folder script.directory() gives inside the step; the scene's own when nil

function BossStep.new() return setmetatable({}, BossStep) end

-- The names a step's data goes by in BossStep.define, and the fields they set.
local STEP_DATA = {
  title = "title",
  life = "life",
  lives = "lives",
  timer = "timerSeconds",
  spell = "isSpell",
  bonus = "spellScore",
  lastSpell = "isLastSpell",
  durable = "isDurable",
  requireAllDown = "requireAllDown",
  directory = "scriptDirectory",
}

-- A step declared as data: a class built on `base` (BossStep when left out) with those values, and a new() that makes one.
--
--   local MidnightReverie = BossStep.define(ExRumiaStep, { title = "Midnight Reverie", life = 300, timer = 60, bonus = 30000 })
--   function MidnightReverie:work() ... end
--
-- `timer` is in seconds; `spell = true` makes it a spell card from the start (otherwise it calls startSpell when it declares one).
function BossStep.define(base, data)
  if data == nil then
    base, data = BossStep, base
  end
  local class = Class.define(base)
  for key, value in pairs(data) do
    local field = STEP_DATA[key]
    if not field then error("not a boss step value: " .. tostring(key), 2) end
    class[field] = value
  end
  function class.new() return setmetatable({}, class) end
  return class
end

-- The life of each boss of the step.
function BossStep:livesList() return self.lives or { self.life } end

-- Whether the spell card counts as captured, asked when its bosses are down: in time (a durable spell may time out), with no bomb and
-- no miss. A step with other rules defines its own.
function BossStep:isCaptured()
  return (self.isDurable or not self.scene:isTimedOut()) and self.scene:shootdownCount() == 0 and self.scene:bombCount() == 0
end

-- The bonus the spell is worth right now: spellScore, shrinking with the clock unless durable. It is never more than the full bonus,
-- also when setTimer gave the step more time than it began with. A step with other rules defines its own.
function BossStep:currentBonus()
  local original = self.scene:originalTimerFrames()
  if self.isDurable or original <= 0 then return self.spellScore end
  return self.spellScore * math.min(self.scene:timerFrames() / original, 1)
end

-- The step's clock: given the frames that are left, returns how many are left after this frame (fractions count; at 0 the time is up).
-- Asked every frame while there is time left. A step with a clock of its own defines its own.
function BossStep:nextTimer(frames) return frames - 1 end

-- ObjEnemyBossScene_StartSpell: this step is now a spell card (the HUD announces it, the bonus rules apply).
function BossStep:startSpell() self.scene:startSpell() end

-- ---- BossScene ----

local BossScene = {}
BossScene.__index = BossScene

-- The scene currently running (what the HUD shows); nil outside boss fights.
BossScene.current = nil

function BossScene.new()
  return setmetatable({
    isDeleted = false, -- true once every step has been played (the old Obj_IsDeleted(scene)); steps may still be finishing
    onDeleted = nil,   -- called when isDeleted becomes true
    _groups = {},      -- the steps, by group; groups are played in order, the steps of a group in order
    _running = {},
    _active = nil,
    _group = 0,
    _index = -1,
    _listeners = { spellStarted = {}, timeout = {}, spellGained = {}, stepEnded = {} },
    results = {},      -- one per step that has ended, in order: { step, spell, captured, bonus } (see BossScene.fight)
  }, BossScene)
end

-- Plays a boss fight of `steps`, one after the other, in the running task (a boss fight scene: Scene.play(BossScene.fight, steps)), and
-- returns how each step ended, in order: { step = the step, spell = was it a spell card, captured = was the spell captured, bonus =
-- what that added to the score (0 when not captured) }.
function BossScene.fight(steps)
  local scene = BossScene.new()
  for _, step in ipairs(steps) do scene:add(0, step) end
  scene:run()
  return scene.results
end

-- fn is called when: "spellStarted" a spell card begins; "timeout" the timer ran out (the bosses' life has just been set to 0, and a
-- durable spell can still be captured: "spellGained" follows in the same frame); "spellGained" one was captured (the argument is the bonus, already added
-- to the score); "stepEnded" the active step ended and the next one is about to start.
function BossScene:connect(event, fn)
  local list = self._listeners[event]
  assert(list, "unknown boss scene event " .. tostring(event))
  list[#list + 1] = fn
end

-- Stops calling a function given to connect.
function BossScene:disconnect(event, fn)
  local list = self._listeners[event]
  for i, candidate in ipairs(list) do
    if candidate == fn then
      table.remove(list, i)
      return
    end
  end
end

function BossScene:_emit(event, ...)
  -- (a copy: a listener may disconnect itself)
  local listeners = table.move(self._listeners[event], 1, #self._listeners[event], 1, {})
  for _, fn in ipairs(listeners) do fn(...) end
end

-- Adds a step to group `group` (0-based). The steps of a group are played one after the other, then the next group.
function BossScene:add(group, step)
  while #self._groups <= group do self._groups[#self._groups + 1] = {} end
  local steps = self._groups[group + 1]
  steps[#steps + 1] = step
end

local function sum(list)
  local total = 0
  for _, value in ipairs(list) do total = total + value end
  return total
end

-- ---- information for the HUD (the old INFO_* values) ----

function BossScene:isActive() return self._active ~= nil end

-- The step being played, if any (it receives the stage's events).
function BossScene:activeStep() return self._active and self._active.step or nil end

function BossScene:isSpell() return self._active ~= nil and self._active.spell end
function BossScene:isLastSpell() return self._active ~= nil and self._active.step.isLastSpell end
function BossScene:isDurable() return self._active ~= nil and self._active.step.isDurable end

-- The first boss of the active step (what a magic circle follows, say), if it still exists.
function BossScene:primaryBoss()
  local active = self._active
  if active and active.bosses[1] and not active.bosses[1].isDeleted then return active.bosses[1] end
  return nil
end

-- How often the player was hit / used a bomb during the active step (INFO_PLAYER_SHOOTDOWN_COUNT / SPELL_COUNT).
function BossScene:shootdownCount()
  return self._active and State.playerShootdowns - self._active.shootdownsAtStart or 0
end

function BossScene:bombCount()
  return self._active and State.playerBombs - self._active.bombsAtStart or 0
end

-- ObjEnemyBossScene_SetSpellTimer: sets what is left of the step's time, in frames
function BossScene:setTimer(frames)
  if self._active then self._active.timer = frames end
end
function BossScene:timerFrames() return self._active and math.ceil(self._active.timer) or 0 end
function BossScene:originalTimerFrames() return self._active and self._active.originalTimer or 0 end

-- Whole seconds left (INFO_TIMER).
function BossScene:timerSeconds() return math.floor(self:timerFrames() / StandardFps) end

-- Whether the step's time is up. A step without a time limit has all the time there is.
function BossScene:isTimedOut()
  local active = self._active
  return active ~= nil and active.timer <= 0 and (active.originalTimer > 0 or active.ranOut)
end

-- The bonus the spell is worth right now (the step's currentBonus), in whole points.
function BossScene:spellScore() return self._active and Types.truncate(self._active.step:currentBonus()) or 0 end

-- How many step groups are still to come after the current one.
function BossScene:remainingSteps() return math.max(#self._groups - self._group - 1, 0) end

function BossScene:activeStepTotalMaxLife()
  local steps = self._groups[self._group + 1]
  if not steps then return 0 end
  local total = 0
  for _, step in ipairs(steps) do total = total + sum(step:livesList()) end
  return total
end

function BossScene:activeStepTotalLife()
  local steps = self._groups[self._group + 1]
  if not steps then return 0 end

  local total = 0
  for i = math.max(self._index, 0), #steps - 1 do
    if i == self._index and self._active then
      for _, boss in ipairs(self._active.bosses) do total = total + boss.life end
    else
      total = total + sum(steps[i + 1]:livesList())
    end
  end
  return total
end

-- Cumulative life share at the end of each step of the group (for the bar's dividers).
function BossScene:activeStepLifeRates()
  local steps = self._groups[self._group + 1]
  if not steps then return {} end

  local max = self:activeStepTotalMaxLife()
  local rate = 0
  local rates = {}
  for _, step in ipairs(steps) do
    rate = rate + (max > 0 and sum(step:livesList()) / max or 0)
    rates[#rates + 1] = rate
  end
  return rates
end

-- Every step has been played: the old Obj_IsDeleted(scene). `onDeleted` (if set) is told at that moment.
function BossScene:_markDeleted()
  self.isDeleted = true
  if self.onDeleted then self.onDeleted() end
end

function BossScene:startSpell()
  local active = self._active
  if not active or active.spell then return end
  active.spell = true
  self:_emit("spellStarted")
end

-- Runs the whole fight; ends once every step has been played and all their tasks have finished. Run it as a task.
function BossScene:run()
  BossScene.current = self
  if not self:_nextStep() then self:_markDeleted() end

  while true do
    -- every step's tasks, in the order the steps began
    local running = table.move(self._running, 1, #self._running, 1, {})
    for _, step in ipairs(running) do
      task.groupTick(step.group)
      if task.groupCount(step.group) == 0 then
        for i, candidate in ipairs(self._running) do
          if candidate == step then
            table.remove(self._running, i)
            break
          end
        end
        task.groupDestroy(step.group)
      end
    end

    if not self.isDeleted then self:_work() end
    if self.isDeleted and #self._running == 0 then break end

    yield()
  end

  if BossScene.current == self then BossScene.current = nil end
end

local function allDeleted(bosses)
  for _, boss in ipairs(bosses) do
    if not boss.isDeleted then return false end
  end
  return true
end

local function down(boss) return boss.isDeleted or boss.life <= 0 end

-- What the step's own clock makes of the time left. One that fails is not asked again: the time runs as usual then.
local function nextTimer(active)
  if not active.clockFailed then
    local ok, left = pcall(active.step.nextTimer, active.step, active.timer)
    if ok and type(left) == "number" and math.abs(left) < math.huge then return math.max(left, 0) end
    active.clockFailed = true
    warn("nextTimer of a boss step failed: " .. (if ok then "it has to return a number, not " .. tostring(left) else tostring(left)))
  end
  return math.max(active.timer - 1, 0)
end

function BossScene:_work()
  local current = self._active

  for i, boss in ipairs(current.bosses) do
    if not boss.isDeleted then current.lastPositions[i] = { x = boss.x, y = boss.y } end
  end

  if current.readyNext then
    -- Wait until the step's script has removed its bosses, then start the next one. A script that has failed (an error in its end
    -- sequence) would never remove them and the fight would stand still for good, with the next boss never coming: after ten seconds
    -- the bosses are removed here.
    current.readyFrames = (current.readyFrames or 0) + 1
    if current.readyFrames > 600 then
      for _, boss in ipairs(current.bosses) do
        if not boss.isDeleted then
          warn("a boss step did not remove its boss in ten seconds: removing it")
          boss:delete()
        end
      end
    end
    if allDeleted(current.bosses) and not self:_nextStep() then self:_markDeleted() end
    return
  end

  local zeroTimer = false
  if current.timer > 0 then
    current.timer = nextTimer(current)
    if current.timer == 0 then
      zeroTimer = true
      current.ranOut = true
    end
  end

  local endLastSpell = current.step.isLastSpell and State.playerShootdowns > current.shootdownsAtStart

  if zeroTimer or endLastSpell then
    for _, boss in ipairs(current.bosses) do boss.life = 0 end
  end
  if zeroTimer then self:_emit("timeout") end

  local ready
  if current.step.requireAllDown then
    ready = true
    for _, boss in ipairs(current.bosses) do
      if not down(boss) then ready = false break end
    end
  else
    ready = false
    for _, boss in ipairs(current.bosses) do
      if down(boss) then ready = true break end
    end
  end

  if not ready then return end

  local result = { step = current.step, spell = current.spell, captured = false, bonus = 0 }
  if current.spell then
    -- The step may have rules of its own; an error in them loses the capture, but must not stop the fight
    local ok, captured, score = pcall(function()
      if current.step:isCaptured() then return true, self:spellScore() end
      return false, 0
    end)
    if not ok then warn("isCaptured or currentBonus of a boss step failed: " .. tostring(captured)) end
    if ok and captured then
      Stage.addScore(score)
      result.captured, result.bonus = true, score
      self:_emit("spellGained", score)
    end
  end
  self.results[#self.results + 1] = result
  current.readyNext = true
end

function BossScene:_nextStep()
  local old = self._active
  if old then self:_emit("stepEnded") end

  self._index = self._index + 1
  if self._group >= #self._groups then
    self._active = nil
    return false
  end
  if self._index >= #self._groups[self._group + 1] then
    self._index = 0
    repeat
      self._group = self._group + 1
      if self._group >= #self._groups then
        self._active = nil
        return false
      end
    until #self._groups[self._group + 1] > 0
  end

  local step = self._groups[self._group + 1][self._index + 1]

  -- The step's bosses: one per entry of its lives, continuing from where the previous step's bosses were.
  local bosses = {}
  local lives = step:livesList()
  for i, life in ipairs(lives) do
    local boss = Enemy.create(true)
    boss.life = life
    -- The next boss appears where the previous one was (even though that one is gone by now)
    local at = old and old.lastPositions[i]
    if at then
      boss.x = at.x
      boss.y = at.y
    end
    bosses[i] = boss
  end

  local lastPositions = {}
  for i, boss in ipairs(bosses) do lastPositions[i] = { x = boss.x, y = boss.y } end

  local group = task.newGroup(step.scriptDirectory)
  step.scene = self
  step.bosses = bosses
  step.boss = bosses[1]

  local timer = Types.roundEven(step.timerSeconds * StandardFps)
  local active = {
    step = step,
    group = group,
    bosses = bosses,
    lastPositions = lastPositions,
    timer = timer,
    originalTimer = timer,
    spell = false,
    ranOut = false, -- the timer reached 0
    readyNext = false,
    shootdownsAtStart = State.playerShootdowns,
    bombsAtStart = State.playerBombs,
  }
  self._active = active
  self._running[#self._running + 1] = active

  -- The step's initialize runs now with its own tasks; its main loop is the last task it starts, like a script's
  task.groupRun(group, function()
    if step.initialize then step:initialize() end
  end)
  if step.mainLoop then task.groupSpawn(group, step.mainLoop, step) end

  if step.isSpell then self:startSpell() end
  return true
end

return { BossStep = BossStep, BossScene = BossScene }
