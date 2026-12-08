-- The stage's one player object, created and driven by the stage: it moves with the arrow keys and slow-move key by itself.
-- Firing and bombing are left to the script: poll Player.getKeyState for Shot and Bomb and make shots yourself.
local Class = require("@std/class")
local StgObject = require("@std/stgobject")

local Player = Class.define(StgObject)

local property = Class.property

-- Creates the stage's player object. There is only one meaningful player per stage.
function Player.create()
  return StgObject.wrap(Player, native.Stg_CreatePlayer())
end

-- The raw state of a virtual key (Enums.VirtualKey) as an Enums.KeyState.
function Player.getKeyState(key) return native.Stg_Input_GetVirtualKeyState(key) end

-- The stage's player object, or nil while none has been made.
function Player.current()
  local handle = native.Stg_GetPlayerObjectID()
  if handle < 0 then return nil end
  return StgObject.wrap(Player, handle)
end

property(Player, "life",
  function(self) return native.Stg_Player_GetLife(self.handle) end,
  function(self, value) native.Stg_Player_SetLife(self.handle, value) end)

property(Player, "spell",
  function(self) return native.Stg_Player_GetSpell(self.handle) end,
  function(self, value) native.Stg_Player_SetSpell(self.handle, value) end)

property(Player, "power",
  function(self) return native.Stg_Player_GetPower(self.handle) end,
  function(self, value) native.Stg_Player_SetPower(self.handle, value) end)

-- An Enums.PlayerState
property(Player, "state", function(self) return native.Stg_Player_GetState(self.handle) end)

-- ObjPlayer_AddIntersectionCircleA1: the hit circle plus the graze ring around it (graze radius = hit + graze).
function Player:addIntersectionCircle(offsetX, offsetY, hitRadius, grazeRadius)
  native.Stg_Player_AddIntersectionCircle(self.handle, offsetX, offsetY, hitRadius, grazeRadius)
end

-- SetPlayerClip: the rectangle (frame coordinates) the player stays inside.
function Player:setClip(left, top, right, bottom) native.Stg_Player_SetClip(self.handle, left, top, right, bottom) end

-- SetPlayerRebirthLossFrame: frames of the deathbomb window lost for every hit.
property(Player, "deathbombLoss", nil, function(self, value) native.Stg_Player_SetRebirthLossFrame(self.handle, value) end)

-- SetPlayerSpeed: how fast the player walks, and how fast while the slow key is held.
function Player:setSpeed(fast, slow) native.Stg_Player_SetSpeed(self.handle, fast, slow) end

-- ObjPlayer_ClearIntersection: removes the hit and graze circles (add new ones afterwards).
function Player:clearIntersections() native.Stg_Player_ClearIntersection(self.handle) end

-- The player's hit circle and the graze ring around it, attached once (they replace the ones there were):
--   player:collider{ hitbox = Collider.circle(1), graze = 20 }   -- graze: how far beyond the hit circle a bullet grazes
-- `hitbox` may be a list of circles; each gets the same graze ring.
function Player:collider(spec)
  native.Stg_Player_ClearIntersection(self.handle)
  local hitbox = spec.hitbox
  local circles = hitbox.kind ~= nil and { hitbox } or hitbox
  for _, circle in ipairs(circles) do
    assert(circle.kind == "circle", "a player's hitbox is made of circles")
    native.Stg_Player_AddIntersectionCircle(self.handle, circle.x, circle.y, circle.radius, spec.graze or 0)
  end
end

-- SetPlayerRebirthFrame: the length of the deathbomb window after a hit, in frames.
property(Player, "deathbombFrames", nil, function(self, value) native.Stg_Player_SetRebirthFrame(self.handle, value) end)

-- SetPlayerAutoItemCollectY: items fly to the player while it is at this height or above; a very low value (-10000) turns it off.
property(Player, "itemCollectLine",
  function(self) return native.Stg_Player_GetItemCollectY(self.handle) end,
  function(self, value) native.Stg_Player_SetItemCollectY(self.handle, value) end)

function Player:setInvincibilityFrame(frames) native.Stg_Player_SetInvincibilityFrame(self.handle, frames) end

-- Frames of invincibility left (GetPlayerInvincibilityFrame).
property(Player, "invincibilityFrame", function(self) return native.Stg_Player_GetInvincibilityFrame(self.handle) end)

-- GetPlayerSpeed: how fast the player walks, and how fast with the slow key held. Returns fast, slow.
function Player:getSpeed() return native.Stg_Player_GetSpeed(self.handle, 0), native.Stg_Player_GetSpeed(self.handle, 1) end

-- GetPlayerClip: the rectangle the player stays inside. Returns left, top, right, bottom.
function Player:getClip()
  local handle = self.handle
  return native.Stg_Player_GetClip(handle, 0), native.Stg_Player_GetClip(handle, 1),
    native.Stg_Player_GetClip(handle, 2), native.Stg_Player_GetClip(handle, 3)
end

-- SetForbidPlayerShot / SetForbidPlayerSpell: the player cannot shoot / bomb while true (write-only).
property(Player, "forbidShot", nil, function(self, value) native.Stg_Player_SetForbidShot(self.handle, value and 1 or 0) end)
property(Player, "forbidSpell", nil, function(self, value) native.Stg_Player_SetForbidSpell(self.handle, value and 1 or 0) end)

-- IsPermitPlayerShot / IsPermitPlayerSpell: whether the player may shoot / bomb right now (read-only).
property(Player, "canShoot", function(self) return native.Stg_Player_IsPermitShot(self.handle) ~= 0 end)
property(Player, "canBomb", function(self) return native.Stg_Player_IsPermitSpell(self.handle) ~= 0 end)

-- IsPlayerLastSpellWait: the player has been hit and a bomb may still save them (read-only).
property(Player, "isWaitingLastSpell", function(self) return native.Stg_Player_IsWaitLastSpell(self.handle) ~= 0 end)

-- IsPlayerSpellActive: a bomb is going on (read-only).
property(Player, "isSpellActive", function(self) return native.Stg_Player_IsSpellActive(self.handle) ~= 0 end)

-- SetPlayerItemScope: the radius within which the player picks items up (write-only).
property(Player, "itemScope", nil, function(self, value) native.Stg_Player_SetItemScope(self.handle, value) end)

-- SetPlayerInvincibleGraze: whether the player still grazes while invincible (write-only).
property(Player, "grazeWhileInvincible", nil, function(self, value) native.Stg_Player_SetInvincibleGraze(self.handle, value and 1 or 0) end)

-- SetPlayerIntersectionEraseShot: whether a hit clears the shot that did it (write-only).
property(Player, "eraseShotsOnHit", nil, function(self, value) native.Stg_Player_SetEraseShotOnHit(self.handle, value and 1 or 0) end)

-- SetPlayerStateEndEnable: whether the player may reach the End state when out of lives (write-only).
property(Player, "stateEndEnabled", nil, function(self, value) native.Stg_Player_SetStateEndEnable(self.handle, value and 1 or 0) end)

-- SetPlayerShootdownEventEnable: whether a hit sends the shoot-down event (write-only).
property(Player, "shootdownEvent", nil, function(self, value) native.Stg_Player_SetShootdownEventEnable(self.handle, value and 1 or 0) end)

-- SetPlayerDownStateFrame: the frames the player stays down after a hit (write-only).
property(Player, "downStateFrame", nil, function(self, value) native.Stg_Player_SetDownStateFrame(self.handle, value) end)

-- SetPlayerRebirthPosition: where the player comes back after a hit.
function Player:setRebirthPosition(x, y) native.Stg_Player_SetRebirthPosition(self.handle, x, y) end

-- KillPlayer: the player is hit (by nothing in particular).
function Player:kill() native.Stg_Player_Kill(self.handle) end

-- The bomb is over; the next one may start.
function Player:endSpell() native.Stg_Player_EndSpell(self.handle) end

return Player
