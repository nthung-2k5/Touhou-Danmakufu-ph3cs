-- The stage framework: what the original engine supplied around every stage script through its default system and player scripts
-- (script/default_system, script/player/default_player) - the shot sheet, the player and the background - plus the stage's events,
-- fired as the signals of @std/game/events, and, for a boss-step script, the boss scene that plays it.
--
-- The engine loads this script before the stage script, as a script of its own: what it starts with task.spawn runs first in every
-- frame, before the stage script's tasks, in the order it is started here. Do not load it yourself.
local Enums = require("@std/core/enums")
local Shot = require("@std/bullets/shot")
local Enemy = require("@std/game/enemy")
local Item = require("@std/game/item")
local State = require("@std/internal/framework_state")
local BossScene = require("@std/game/bossscene").BossScene
local Hud = require("@std/ui/hud")
local IceMountain = require("@std/draw/icemountain")
local Events = require("@std/game/events")

local EVENT = Enums.StageEvent
local ShotDeleteEffect = Enums.ShotDeleteEffect

local DEFAULT_SYSTEM = "script/default_system/"

-- The class an object an event names is wrapped in, by its kind; scripts have no wrapper for the others (a bomb, say)
local HIT_CLASSES = {
  [Enums.ObjectType.Shot] = Shot,
  [Enums.ObjectType.LooseLaser] = Shot,
  [Enums.ObjectType.StraightLaser] = Shot,
  [Enums.ObjectType.CurveLaser] = Shot,
  [Enums.ObjectType.Enemy] = Enemy,
  [Enums.ObjectType.EnemyBoss] = Enemy,
}

-- What the event says was hit, or did the hitting: a Shot or an Enemy; nil for nothing, or an object scripts have no wrapper for.
local function hitObject(e)
  local class = HIT_CLASSES[e.hitType]
  if class == nil or e.b < 0 then return nil end
  return class.fromHandle(e.b)
end

-- The signal of @std/game/events each kind of event fires, and the values it fires with: shotDeleted(effect, shotDataId, x, y),
-- playerShotDeleted(shot, shotDataId, hitObject, x, y), graze(shot, x, y), playerHit(hitObject), playerShootdown(), playerRebirth(),
-- playerSpell(), itemGet(item, type, x, y), itemCollect(item, type, collectType, parameter), itemCancel(item, type, cancelType).
local SIGNALS = {
  [EVENT.ShotDeleteImmediate] = { "shotDeleted", function(e) return ShotDeleteEffect.Immediate, e.a, e.x, e.y end },
  [EVENT.ShotDeleteFade] = { "shotDeleted", function(e) return ShotDeleteEffect.Fade, e.a, e.x, e.y end },
  [EVENT.ShotDeleteToItem] = { "shotDeleted", function(e) return ShotDeleteEffect.ConvertToItem, e.a, e.x, e.y end },
  [EVENT.PlayerShotDeleted] = { "playerShotDeleted", function(e) return Shot.fromHandle(e.objectId), e.a, hitObject(e), e.x, e.y end },
  [EVENT.Graze] = { "graze", function(e) return Shot.fromHandle(e.objectId), e.x, e.y end },
  [EVENT.PlayerHit] = { "playerHit", hitObject },
  [EVENT.PlayerShootdown] = { "playerShootdown", function() end },
  [EVENT.PlayerRebirth] = { "playerRebirth", function() end },
  [EVENT.PlayerSpell] = { "playerSpell", function() end },
  [EVENT.ItemGet] = { "itemGet", function(e) return Item.fromHandle(e.objectId), e.a, e.x, e.y end },
  [EVENT.ItemCollect] = { "itemCollect", function(e) return Item.fromHandle(e.objectId), e.a, e.b, e.value end },
  [EVENT.ItemCancel] = { "itemCancel", function(e) return Item.fromHandle(e.objectId), e.a, e.b end },
}

-- Fires the signal of the event, if anyone listens (listeners that fail are reported by the signal).
local function fireSignal(event)
  local entry = SIGNALS[event.kind]
  if entry == nil then return end

  -- What decides whether a spell card is captured, whoever listens; before the listeners, so they see the new count
  if event.kind == EVENT.PlayerShootdown then
    State.playerShootdowns += 1
  elseif event.kind == EVENT.PlayerSpell then
    State.playerBombs += 1
  end

  local signal = Events[entry[1]]
  if signal:hasConnections() then signal:fire(entry[2](event)) end
end

-- What a listener of playerHitting, playerMissing and playerBombing gets
local Attempt = {}
Attempt.__index = Attempt

function Attempt:cancel()
  if self._decided then error("too late to cancel: listen with connect, and call cancel in the listener without waiting first", 2) end
  self.cancelled = true
end

-- By PlayerDecision::Kind (Stage/Events.hpp)
local ATTEMPTS = { [0] = "playerHitting", [1] = "playerMissing", [2] = "playerBombing" }
local CANCELLED = -1

-- Fires the signals of the stage's events (hits, grazes, items, bombs ...). It is a task of the framework, so a task a listener spawns
-- starts at once (in the framework's tasks), as one started by an event of the original did.
local function dispatchEvents()
  while true do
    local count
    repeat
      local events = native.Stg_DrainEvents(256)
      count = #events
      for i = 1, count do fireSignal(events[i]) end
    until count < 256

    yield()
  end
end

-- The framework's own tasks are the engine's, not script code: like a main loop they first run next frame (task.spawn from an
-- initialize runs at once). Queued now, so they keep their order.
local function spawnNextFrame(fn, ...)
  local args = table.pack(...)
  task.spawn(function()
    yield()
    fn(table.unpack(args, 1, args.n))
  end)
end

return {
  -- The engine asks before something happens to the player: returns what it costs, or CANCELLED. (LuauStage::decidePlayer)
  decidePlayer = function(_, kind, hitObjectId, hitType, cost)
    local name = ATTEMPTS[kind]
    local signal = Events[name]
    if not signal:hasConnections() then return cost end

    local attempt = setmetatable({ cancelled = false }, Attempt)
    if name == "playerHitting" then
      attempt.by = hitObject({ hitType = hitType, b = hitObjectId })
    else
      attempt.cost = cost
    end
    signal:fire(attempt)
    attempt._decided = true

    if attempt.cancelled then return CANCELLED end
    if name == "playerHitting" then return cost end
    local asked = attempt.cost
    if type(asked) == "number" and asked >= 0 and asked < math.huge then return asked end
    warn(name .. ": cost must be a number of 0 or more, not " .. tostring(asked))
    return cost
  end,

  initialize = function()
    State.reset()
    Events.reset() -- no listener outlives its stage
    BossScene.current = nil -- a stage stopped in the middle of a fight leaves its scene behind
    local info = stage.info()

    -- first, so the other tasks see this frame's events handled
    spawnNextFrame(dispatchEvents)

    -- The player is a module of its own: a table with new(), which makes an object with create() and run()
    local playerModule = require(info.playerPath)

    -- The default enemy shot sheet; the DS ids refer to it
    Shot.loadEnemyShotData(DEFAULT_SYSTEM .. "Default_ShotData.toml")

    local player = playerModule.new()
    State.player = player
    player:create() -- before the stage script's initialize, so scripts can fetch the player there
    stage.applyCarry() -- what the package carried over from the stage before: it goes over the player's own starting values
    player:run()    -- the player's tasks start here, in the framework's, at once (as those of its @Initialize)

    -- The heads-up display (a package with a HUD of its own runs that one instead; a script with its own interface draws its own)
    if not info.customHud and not info.packageHud then spawnNextFrame(Hud.runForStage) end

    -- The IceMountain background
    if string.find(string.lower(info.background), "icemountain", 1, true) then
      spawnNextFrame(IceMountain.run)
    end

    if info.kind == "single" then
      -- A Single script is one step of a boss scene (the original wrapped it in System_SingleStage.txt): the scene makes the boss,
      -- runs the script as its step and ends the stage once every step has been played
      -- (loaded as the script itself would be, so that its own "./x" requires start from its folder rather than the framework's)
      local directory = string.match(info.scriptPath, "^(.*/)") or ""
      local loader = task.newGroup(directory)
      local module = task.groupRun(loader, function() return require(info.scriptPath) end)
      task.groupDestroy(loader)
      local step = type(module.new) == "function" and module.new() or module
      if rawget(step, "hud") ~= nil then error(info.scriptPath .. " sets hud, which is for package scripts") end
      step.scriptDirectory = string.match(info.scriptPath, "^(.*/)") or "" -- the step's own folder, not the framework's

      local scene = BossScene.new()
      scene.onDeleted = stage.sceneDone
      scene:add(0, step)
      spawnNextFrame(scene.run, scene)
    end
  end,
}
