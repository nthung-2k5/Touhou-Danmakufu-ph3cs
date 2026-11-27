-- Port of script/default_system/Default_System.txt: the frame artwork around the playfield and the Score / Graze / Player / Spell
-- counters on its right, plus the boss life bar, the timer and the spell-bonus text while a boss scene runs. Everything is drawn with
-- ordinary render objects; the old render priorities map onto the new layers: below 20 = the background layer (screen coordinates),
-- 20-80 = the world layer (inside the stage frame, frame-local coordinates).
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")
local Player = require("@std/player")
local BossScene = require("@std/bossscene").BossScene

local Hud = {}

local DIR = "script/default_system/img/"
local DIGIT_CELL_WIDTH = 36
local DIGIT_CELL_HEIGHT = 32

local rect, rectFromLTRB, vec3, rgb = Types.rect, Types.rectFromLTRB, Types.vec3, Types.rgb
local RenderLayer, BlendMode = Enums.RenderLayer, Enums.BlendMode

-- A row of digits drawn from the digit sheet, additively, like the original's ObjSpriteList2D.
local DigitRow = {}
DigitRow.__index = DigitRow

function DigitRow.new(count, x, y, layer, renderPriority)
  local list = Objects.SpriteList2D.new()
  list:setTexture(DIR .. "Default_SystemDigit.png")
  list.blendMode = BlendMode.AddRgb
  list.layer = layer or RenderLayer.Background
  list.renderPriority = renderPriority or 0.1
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
    layer = RenderLayer.Background,
    renderPriority = 0.05,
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
    layer = RenderLayer.World,
    renderPriority = 0.6, -- the original: priority 0.6
    position = vec3(x, y, 0),
  }
end

-- TGainSpell: "Spell Card Bonus!" and the bonus for two seconds
local function spellBonusText(score)
  local title = bonusText("Spell Card Bonus!", 32, 98, rgb(128, 128, 255))
  local points = bonusText("+" .. score, 180, 140, rgb(255, 128, 128))

  for _ = 1, 120 do yield() end

  title:delete()
  points:delete()
end

-- The HUD as a task of the stage framework. `custom`: the script draws the frame and the counters itself (the CustomHud header
-- option); the boss's life and time are then its job too.
function Hud.run(custom)
  local score = DigitRow.new(12, 440, 72)
  local graze = DigitRow.new(5, 440, 122)
  local life = DigitRow.new(2, 440, 174)
  local spell = DigitRow.new(2, 440, 226)

  -- Boss HUD: inside the stage frame (world layer, frame-local coordinates)
  local timer = DigitRow.new(2, 352, 0, RenderLayer.World, 0.75) -- (the original: priority 0.75)
  local bossLife = Objects.SpriteList2D.new()
  local effects = task.newGroup() -- short-lived things such as the spell bonus text
  local subscribedScene = nil
  local lastRemainingSteps = -1
  local lifeRateRender = 0

  bossLife:setTexture(DIR .. "Default_System.png")
  bossLife.layer = RenderLayer.World
  bossLife.renderPriority = 0.7 -- the original: priority 0.7

  if not custom then
    -- Frame artwork: the full 640x480 sheet behind everything
    local frame = Objects.Sprite2D.new { sourceRect = rect(0, 0, 640, 480), destRect = rect(0, 0, 640, 480) }
    frame:setTexture(DIR .. "Default_SystemBackground.png")
    frame.layer = RenderLayer.Background
    frame.renderPriority = 0.01

    label("Score", 48)
    label("Graze", 98)
    label("Player", 150)
    label("Spell", 202)
  end

  local function onSpellGained(points)
    task.groupSpawn(effects, spellBonusText, points)
  end

  -- TBossLife + TBossTimer: life bar with dividers and remaining-step marks, and the time left
  local function showBoss(scene)
    if scene ~= subscribedScene then
      subscribedScene = scene
      if scene and not custom then scene:connect("spellGained", onSpellGained) end
    end

    bossLife:clearVertexCount()

    -- a script with its own interface draws the boss's life and time itself
    if custom then
      timer:show(0, true)
      return
    end

    if scene == nil or scene.isDeleted or not scene:isActive() then
      timer:show(0, true)
      return
    end

    local remaining = scene:remainingSteps()
    if lastRemainingSteps ~= remaining then lifeRateRender = 0 end -- a new step: refill the bar
    lastRemainingSteps = remaining

    local max = scene:activeStepTotalMaxLife()
    local total = scene:activeStepTotalLife()
    local lifeRate = math.min(max > 0 and total / max or 0, lifeRateRender)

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

    lifeRateRender = math.min(lifeRateRender + 0.01, 1)

    timer:show(math.min(scene:timerSeconds(), 99))
  end

  while true do
    local player = Player.current()

    if not custom then
      score:show(Stage.getScore())
      graze:show(math.min(Stage.getGraze(), 99999))
      life:show(player and Types.truncate(Types.clamp(player.life, 0, 99)) or 0)
      spell:show(player and Types.truncate(Types.clamp(player.spell, 0, 99)) or 0)
    end

    showBoss(BossScene.current)
    task.groupTick(effects)

    yield()
  end
end

return Hud
