-- The parts a player script is configured from, instead of hand-written state machines: the burst shot controller, the movement
-- speeds, and bombs as scenes (see Scene, and RumiaPlayer for all of them together).
--
--   local Parts = require("@std/game/playerparts")
--   local shot = Parts.burst {
--     period = 5, length = 30, offsetY = -16,
--     unfocused = { { speed = 15, angle = 270, damage = 1.7, penetration = 3, graphic = 1 }, ... },
--     focused = { ... },
--   }
--   task.spawn(shot.run, shot, player)            -- fires for as long as the task runs
local Enums = require("@std/core/enums")
local Shot = require("@std/bullets/shot")
local Actions = require("@std/engine/actions")

local fround = math.fround
local PlayerState = Enums.PlayerState

local Parts = {}

-- ---- Burst fire ----

local Burst = {}
Burst.__index = Burst

-- A burst shot controller. Pressing shot starts a burst of `length` frames that fires a volley every `period` frames (from its first
-- frame); a tap still fires a whole burst, and holding shot through a burst starts the next one right after it. While focus is held
-- the `focused` volley is fired, otherwise the `unfocused` one. Each volley is a list of player shots fired in order from the player's
-- position (plus offsetX / offsetY): { speed, angle, damage, penetration, graphic }. Two hooks, both optional, run every frame the
-- controller works: onFocusedBurst() while focused during a burst, onUnfocused() while not focused. Nothing happens while the player is
-- not in its normal state (hit, down, ...).
function Parts.burst(options)
  assert(options.period and options.period >= 1, "a burst needs a period (frames between volleys)")
  assert(options.length and options.length >= 1, "a burst needs a length (frames)")
  return setmetatable({
    period = options.period,
    length = options.length,
    offsetX = options.offsetX or 0,
    offsetY = options.offsetY or 0,
    focused = options.focused or options.unfocused or {},
    unfocused = options.unfocused or {},
    onFocusedBurst = options.onFocusedBurst,
    onUnfocused = options.onUnfocused,
    frame = -1,      -- frames into the burst (-1: not firing)
    queued = false,  -- another burst starts when this one ends
  }, Burst)
end

local function volley(shots, x, y)
  for _, s in ipairs(shots) do
    Shot.createPlayerShot(x, y, s.speed, s.angle, s.damage, s.penetration, s.graphic)
  end
end

-- One frame of the controller (run does this every frame).
function Burst:step(player)
  if player.state ~= PlayerState.Normal then return end

  if (Actions.down("shot") or self.queued) and self.frame == -1 then
    self.frame = 0
    self.queued = false
  end
  if Actions.held("shot") and self.frame > 0 then self.queued = true end

  local x = fround(player.x + self.offsetX)
  local y = fround(player.y + self.offsetY)
  local firing = self.frame >= 0 and self.frame % self.period == 0
  if Actions.down("focus") then
    if self.frame ~= -1 and self.onFocusedBurst then self.onFocusedBurst() end
    if firing then volley(self.focused, x, y) end
  else
    if self.onUnfocused then self.onUnfocused() end
    if firing then volley(self.unfocused, x, y) end
  end

  if self.frame >= 0 then self.frame = self.frame + 1 end
  if self.frame == self.length then self.frame = -1 end
end

-- True while a burst is on.
function Burst:isFiring() return self.frame >= 0 end

-- Works every frame, forever: run it as a task (of the player, so it ends with it).
function Burst:run(player)
  while true do
    self:step(player)
    yield()
  end
end

-- ---- Movement ----

-- The player's speeds in px/frame: normal and focused (held focus).
function Parts.movement(player, options)
  player:setSpeed(options.speed, options.focused or options.speed)
end

return Parts
