-- The heads-up display. A stage gets the default one from the stage framework; a package script can have one of its own, which stays on
-- screen while it swaps stages: `hud` of the table its file returns. The engine makes it, updates it every frame after the stage,
-- shows it while a stage plays or is held, and hides it otherwise.
--
--   local Hud = require("@std/ui/hud")
--   local MyHud = Hud.define(Hud.Default)        -- the default HUD with a panel of its own (Hud.define(): from nothing)
--   function MyHud:createPanel() ... end         -- once: make the objects here, not in new()
--   function MyHud:updatePanel(state) ... end    -- every frame
--   return { hud = MyHud.new(), mainLoop = ... }
--
-- What a HUD makes in these functions belongs to it: no stage's end takes it away. A HUD only shows: changing the stage from it, or
-- using the stage's random numbers, would make replays drift.
--
-- Hud.Default is a port of script/default_system/Default_System.txt: the frame artwork around the playfield and the Score / Graze /
-- Player / Spell counters on its right, plus the boss life bar, the timer and the spell-bonus text while a boss scene runs. Everything
-- is drawn with ordinary render objects on named draw layers (@std/draw/layers): the frame artwork and the counters in background space
-- (screen coordinates), the boss life, timer and bonus text in frame space (inside the stage frame, frame-local coordinates).
local Class = require("@std/core/class")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")
local Player = require("@std/game/player")
local BossScene = require("@std/game/bossscene").BossScene

local Hud = {}

-- The scopes of Dnh_World_SetScope: who owns what is made
local SCOPE_STAGE, SCOPE_HUD = 1, 2

-- ---- what every HUD is ----

local Base = Class.define()

function Base.new() return setmetatable({}, Base) end

-- A HUD class built on `base` (one that draws nothing when left out), with a new() that makes one.
function Hud.define(base)
  local class = Class.define(base or Base)
  function class.new() return setmetatable({}, class) end
  return class
end

-- For a HUD to define:
function Base:create() end             -- once, before the first update: make the objects here
function Base:stageStarted() end       -- a stage has started (the listeners of @std/game/events are gone by then: connect them here)
function Base:update(_state) end       -- every frame, after the stage

-- False hides the whole HUD, whatever its objects say.
Class.property(Base, "visible",
  function(self) return not self._hidden end,
  function(self, value) self._hidden = not value end)

-- Calls fn(...) with what it makes belonging to the HUD, whoever calls (a stage's event, say).
local function inScope(self, fn, ...)
  local previous = native.Dnh_World_SetScope(self._scope)
  local result = table.pack(pcall(fn, ...))
  native.Dnh_World_SetScope(previous)
  if not result[1] then error(result[2], 0) end
  return table.unpack(result, 2, result.n)
end

-- task.spawn for a task of the HUD: it goes on from stage to stage, also when a stage's event started it. Returns its handle.
function Base:spawn(fn, ...)
  if not self._group then error("a HUD starts tasks from create() on, not in new()", 2) end
  return inScope(self, task.groupRun, self._group, task.spawnFor, nil, fn, ...)
end

local function work(self)
  self:create()
  while true do
    if self._stage ~= self._seenStage then
      self._seenStage = self._stage
      self:stageStarted()
    end
    self:update(self._state)
    yield()
  end
end

-- One frame of it. `stage` tells one stage from the next.
function Base:_tick(state, stage, scope)
  if not self._group then
    self._scope = scope
    self._group = task.newGroup()
    task.groupSpawn(self._group, work, self)
  end
  self._state, self._stage = state, stage
  inScope(self, task.groupTick, self._group)
end

-- What a HUD shows, as it is now
local function readState(held, paused)
  local player = Player.current()
  return {
    score = Stage.getScore(),
    graze = Stage.getGraze(),
    point = Stage.getPoint(),
    life = player and player.life or 0,
    spell = player and player.spell or 0,
    power = player and player.power or 0,
    boss = BossScene.current,
    isHeld = held,
    isPaused = paused,
  }
end

-- ---- the default HUD ----

local Default = Hud.define()
Hud.Default = Default

local DIR = "script/default_system/img/"
local DIGIT_CELL_WIDTH = 36
local DIGIT_CELL_HEIGHT = 32

local rect, rectFromLTRB, vec3, rgb = Types.rect, Types.rectFromLTRB, Types.vec3, Types.rgb
local BlendMode = Enums.BlendMode

-- A row of digits drawn from the digit sheet, additively, like the original's ObjSpriteList2D.
local DigitRow = {}
DigitRow.__index = DigitRow

function DigitRow.new(count, x, y, drawLayer)
  local list = Objects.SpriteList2D.new()
  list:setTexture(DIR .. "Default_SystemDigit.png")
  list.blendMode = BlendMode.AddRgb
  list.drawLayer = drawLayer or "panel.text"
  list.position = vec3(0, y, 0)
  return setmetatable({ list = list, count = count, x = x, y = y }, DigitRow)
end

-- Rebuilds the quads for `value`, zero-padded to the row width.
function DigitRow:show(value, hidden)
  local list = self.list
  list:clearVertexCount()
  if hidden then return end

  local v = math.max(0, value)
  local digits = {}
  for i = self.count, 1, -1 do
    digits[i] = v % 10
    v = (v - v % 10) / 10
  end

  for i = 1, self.count do
    list.position = vec3(self.x + (i - 1) * 14, self.y, 0)
    list.sourceRect = rect(digits[i] * DIGIT_CELL_WIDTH, 0, DIGIT_CELL_WIDTH, DIGIT_CELL_HEIGHT)
    list.destRect = rect(0, 0, 16, 24)
    list:addVertex()
  end
end

local function label(text, y)
  Objects.Text.new {
    content = text,
    fontSize = 20,
    fontBold = true,
    fontColorTop = rgb(255, 255, 255),
    fontColorBottom = rgb(255, 255, 255),
    fontBorderType = Enums.TextBorderType.Full,
    fontBorderColor = rgb(128, 128, 128),
    fontBorderWidth = 2,
    drawLayer = "panel",
    position = vec3(428, y, 0),
  }
end

local function bonusText(text, x, y, bottom)
  return Objects.Text.new {
    content = text,
    fontSize = 32,
    fontBold = true,
    fontColorTop = rgb(255, 255, 255),
    fontColorBottom = bottom,
    fontBorderType = Enums.TextBorderType.Full,
    fontBorderColor = rgb(255, 255, 255),
    fontBorderWidth = 1,
    drawLayer = "effects", -- (the original: priority 0.6)
    position = vec3(x, y, 0),
  }
end

-- TGainSpell: "Spell Card Bonus!" and the bonus for two seconds, or until the next stage
local function spellBonusText(self, score)
  local stage = self._stage
  local title = bonusText("Spell Card Bonus!", 32, 98, rgb(128, 128, 255))
  local points = bonusText("+" .. score, 180, 140, rgb(255, 128, 128))

  for _ = 1, 120 do
    yield()
    if self._stage ~= stage then break end
  end

  title:delete()
  points:delete()
end

function Default:create()
  self:createPanel()
  self:createBoss()
end

function Default:update(state)
  self:updatePanel(state)
  self:updateBoss(state)
end

-- The frame artwork, the labels and the counters
function Default:createPanel()
  self._counters = {
    score = DigitRow.new(12, 440, 72),
    graze = DigitRow.new(5, 440, 122),
    life = DigitRow.new(2, 440, 174),
    spell = DigitRow.new(2, 440, 226),
  }

  -- Frame artwork: the full 640x480 sheet behind everything
  local frame = Objects.Sprite2D.new { sourceRect = rect(0, 0, 640, 480), destRect = rect(0, 0, 640, 480) }
  frame:setTexture(DIR .. "Default_SystemBackground.png")
  frame.drawLayer = "backdrop"

  label("Score", 48)
  label("Graze", 98)
  label("Player", 150)
  label("Spell", 202)
end

function Default:updatePanel(state)
  local counters = self._counters
  if not counters then return end -- (a createPanel of its own made none)
  counters.score:show(state.score)
  counters.graze:show(math.min(state.graze, 99999))
  counters.life:show(Types.truncate(Types.clamp(state.life, 0, 99)))
  counters.spell:show(Types.truncate(Types.clamp(state.spell, 0, 99)))
end

-- The boss's life bar and the timer, inside the stage frame (frame-local coordinates)
function Default:createBoss()
  local bossLife = Objects.SpriteList2D.new()
  bossLife:setTexture(DIR .. "Default_System.png")
  bossLife.drawLayer = "hud" -- (the original: priority 0.7)
  self._boss = {
    timer = DigitRow.new(2, 352, 0, "hud.top"), -- (the original: priority 0.75)
    life = bossLife,
    scene = nil,
    remaining = -1,
    lifeRate = 0,
  }
end

-- A spell card was captured
function Default:spellGained(bonus) self:spawn(spellBonusText, self, bonus) end

-- TBossLife + TBossTimer: life bar with dividers and remaining-step marks, and the time left
function Default:updateBoss(state)
  local boss = self._boss
  if not boss then return end -- (a createBoss of its own made none)
  local scene = state.boss
  if scene ~= boss.scene then
    boss.scene = scene
    if scene then scene:connect("spellGained", function(bonus) inScope(self, self.spellGained, self, bonus) end) end
  end

  local bossLife = boss.life
  bossLife:clearVertexCount()

  if scene == nil or scene.isDeleted or not scene:isActive() then
    boss.timer:show(0, true)
    return
  end

  local remaining = scene:remainingSteps()
  if boss.remaining ~= remaining then boss.lifeRate = 0 end -- a new step: refill the bar
  boss.remaining = remaining

  local max = scene:activeStepTotalMaxLife()
  local total = scene:activeStepTotalLife()
  local lifeRate = math.min(max > 0 and total / max or 0, boss.lifeRate)

  bossLife.sourceRect = rectFromLTRB(1, 1, 127, 11)
  bossLife.destRect = rectFromLTRB(72, 8, 72 + 270 * lifeRate, 12)
  bossLife:addVertex()

  -- Dividers between the steps of this life bar
  bossLife.sourceRect = rectFromLTRB(132, 1, 137, 11)
  local rates = { 0 }
  for _, rate in ipairs(scene:activeStepLifeRates()) do rates[#rates + 1] = rate end
  for _, rate in ipairs(rates) do
    local x = 72 + 270 * (1 - rate)
    bossLife.destRect = rectFromLTRB(x - 1, 4, x + 1, 14)
    bossLife:addVertex()
  end

  -- One mark per remaining life bar
  bossLife.sourceRect = rectFromLTRB(1, 1, 127, 11)
  for i = 0, remaining - 1 do
    local step = 58 / remaining
    bossLife.destRect = rectFromLTRB(4 + i * step + 2, 8, 4 + (i + 1) * step, 12)
    bossLife:addVertex()
  end

  boss.lifeRate = math.min(boss.lifeRate + 0.01, 1)

  boss.timer:show(math.min(scene:timerSeconds(), 99))
end

-- ---- who runs them ----

-- The default HUD of one stage, as a task of the stage framework: it comes and goes with the stage.
function Hud.runForStage()
  local hud = Default.new()
  while true do
    hud:_tick(readState(false, false), true, SCOPE_STAGE)
    yield()
  end
end

-- The package's HUD on screen now, and what it last showed (@std/game/stages runs it; one package plays one stage at a time)
local current = nil
local lastState = nil
local shown = false

-- Whether the package's HUD is on screen.
function Hud._isShown() return shown end

local function drop()
  if not current then return end
  if current._group then
    pcall(task.groupStop, current._group) -- (its package may be gone, and the group with it)
    pcall(task.groupDestroy, current._group)
    current._group = nil
  end
  current, lastState = nil, nil
  native.Dnh_World_ClearHud()
end

-- One frame of the package's HUD, over `run` (nil: the stage has just ended, and the next may be about to start: it goes on showing
-- what it did). Another HUD than the last time takes its place.
function Hud._tickPackage(hud, run)
  if hud ~= current then
    drop()
    current = hud
  end
  if not hud then
    Hud._hidePackage()
    return
  end

  if run then
    lastState = readState(run:isHeld(), run:isPaused())
  elseif lastState then
    lastState = table.clone(lastState)
    lastState.boss = nil -- (it went with the stage)
  else
    return
  end
  shown = hud.visible
  native.Dnh_World_SetHudVisible(shown and 1 or 0)
  hud:_tick(lastState, run or hud._stage, SCOPE_HUD)
end

function Hud._hidePackage()
  shown = false
  native.Dnh_World_SetHudVisible(0)
end

-- Raises an error for a package's `hud` that is none.
function Hud._check(hud)
  if type(hud) ~= "table" or type(hud._tick) ~= "function" then
    error("the package's hud is not a HUD: make one with Hud.define(...).new() of @std/ui/hud", 3)
  end
end

return Hud
