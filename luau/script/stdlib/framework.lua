-- The stage framework: what the original engine supplied around every stage script through its default system and player scripts
-- (script/default_system, script/player/default_player) - the shot sheet, the player and the background - plus the dispatch of the
-- stage's events to the scripts' handlers and, for a boss-step script, the boss scene that plays it.
--
-- The engine loads this script before the stage script, as a script of its own: what it starts with task.spawn runs first in every
-- frame, before the stage script's tasks, in the order it is started here. Do not load it yourself.
local Enums = require("@std/enums")
local Shot = require("@std/shot")
local State = require("@std/framework_state")
local BossScene = require("@std/bossscene").BossScene
local Hud = require("@std/hud")
local MagicCircle = require("@std/magiccircle")
local IceMountain = require("@std/icemountain")
local Events = require("@std/events")

local EVENT = Enums.StageEvent
local ShotDeleteEffect = Enums.ShotDeleteEffect

local DEFAULT_SYSTEM = "script/default_system/"

-- The handler of each kind of event, and what it is called with. A script (or the player, or a boss step) names the ones it cares
-- about: onShotDeleted(effect, shotDataId, x, y), onPlayerShotDeleted(shot, shotDataId, hitObject, x, y), onGraze(shot, x, y),
-- onPlayerHit(hitObject), onPlayerShootdown(), onPlayerRebirth(), onPlayerSpell(), onItemGet(item, type, x, y),
-- onItemCollect(item, type, collectType, parameter), onItemCancel(item, type, cancelType).
-- Each entry: the handler's name, what it is called with, and the signal of @std/events fired with the same values.
local HANDLERS = {
  [EVENT.ShotDeleteImmediate] = { "onShotDeleted", function(e) return ShotDeleteEffect.Immediate, e.a, e.x, e.y end, "shotDeleted" },
  [EVENT.ShotDeleteFade] = { "onShotDeleted", function(e) return ShotDeleteEffect.Fade, e.a, e.x, e.y end, "shotDeleted" },
  [EVENT.ShotDeleteToItem] = { "onShotDeleted", function(e) return ShotDeleteEffect.ConvertToItem, e.a, e.x, e.y end, "shotDeleted" },
  [EVENT.PlayerShotDeleted] = { "onPlayerShotDeleted", function(e) return e.objectId, e.a, e.b, e.x, e.y end, "playerShotDeleted" },
  [EVENT.Graze] = { "onGraze", function(e) return e.objectId, e.x, e.y end, "graze" },
  [EVENT.PlayerHit] = { "onPlayerHit", function(e) return e.b end, "playerHit" },
  [EVENT.PlayerShootdown] = { "onPlayerShootdown", function() end, "playerShootdown" },
  [EVENT.PlayerRebirth] = { "onPlayerRebirth", function() end, "playerRebirth" },
  [EVENT.PlayerSpell] = { "onPlayerSpell", function() end, "playerSpell" },
  [EVENT.ItemGet] = { "onItemGet", function(e) return e.objectId, e.a, e.x, e.y end, "itemGet" },
  [EVENT.ItemCollect] = { "onItemCollect", function(e) return e.objectId, e.a, e.b, e.value end, "itemCollect" },
  [EVENT.ItemCancel] = { "onItemCancel", function(e) return e.objectId, e.a, e.b end, "itemCancel" },
}

-- Fires the signal of the event, if anyone listens (listeners that fail are reported by the signal).
local function fireSignal(event)
  local entry = HANDLERS[event.kind]
  if entry == nil then return end
  local signal = Events[entry[3]]
  if signal:listenerCount() > 0 then signal:fire(entry[2](event)) end
end

-- Calls the handler of `target` for the event, if it has one. A handler that fails is reported and does not stop the stage.
local function dispatch(target, event)
  if target == nil then return end

  local entry = HANDLERS[event.kind]
  if entry == nil then return end

  local handler = target[entry[1]]
  if handler == nil then return end

  local ok, err = pcall(handler, target, entry[2](event))
  if not ok then warn(entry[1] .. " handler failed: " .. tostring(err)) end
end

-- Hands the stage's events (hits, grazes, items, bombs ...) to the player, the stage script and the active boss step. It is a task
-- of the framework, so whatever a handler starts begins on the next frame, like anything spawned by a task.
local function dispatchEvents()
  while true do
    local count
    repeat
      local events = native.Stg_DrainEvents(256)
      count = #events

      local scriptTable = stage.scriptTable()
      local scene = BossScene.current -- whoever made it: the stage script, or the framework for a boss-step script
      for i = 1, count do
        local event = events[i]
        dispatch(State.player, event)
        dispatch(scriptTable, event)
        dispatch(scene and scene:activeStep(), event)
        fireSignal(event)
      end
    until count < 256

    yield()
  end
end

return {
  initialize = function()
    State.reset()
    Events.reset() -- no listener outlives its stage
    BossScene.current = nil -- a stage stopped in the middle of a fight leaves its scene behind
    local info = stage.info()

    -- first, so the other tasks see this frame's events handled
    task.spawn(dispatchEvents)

    -- The player is a module of its own: a table with new(), which makes an object with create(), run() and event handlers
    local playerModule = require(info.playerPath)

    -- The default enemy shot sheet; the DS ids refer to it
    Shot.loadEnemyShotData(DEFAULT_SYSTEM .. "Default_ShotData.txt")

    local player = playerModule.new()
    State.player = player
    player:create() -- before the stage script's initialize, so scripts can fetch the player there
    player:run()    -- the player's tasks start here, in the framework's

    -- The heads-up display, and the magic circle under the boss (a script with its own interface draws its own)
    task.spawn(Hud.run, info.customHud)
    if not info.customHud then task.spawn(MagicCircle.watch) end

    -- The IceMountain background
    if string.find(string.lower(info.background), "icemountain", 1, true) then
      task.spawn(IceMountain.run)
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
      step.scriptDirectory = string.match(info.scriptPath, "^(.*/)") or "" -- the step's own folder, not the framework's

      local scene = BossScene.new()
      scene.onDeleted = stage.sceneDone
      scene:add(0, step)
      task.spawn(scene.run, scene)
    end
  end,
}
