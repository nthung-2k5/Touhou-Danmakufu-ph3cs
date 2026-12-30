-- A stage object drawn as a sprite of its own picture: an enemy or the player (shots and items take theirs from a shot or item sheet).
-- Give it a texture and its rectangles, or let a sprite animation file pick them (animate).
local Class = require("@std/core/class")
local Types = require("@std/core/types")
local StgObject = require("@std/game/stgobject")

local StgSpriteObject = Class.define(StgObject)

local property = Class.property

-- ObjPrim_SetTexture: the picture the object is drawn from.
function StgSpriteObject:setTexture(path) native.Stg_Object_SetTexture(self.handle, path) end

-- The part of the texture the object shows: a rectangle {x, y, width, height}.
function StgSpriteObject:setSourceRect(rect)
  self._sourceWidth, self._sourceHeight = rect.width, rect.height
  native.Stg_Sprite_SetSourceRect(self.handle, rect.x, rect.y, rect.width, rect.height)
end

-- ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect).
function StgSpriteObject:setDestCenter()
  local width, height = self._sourceWidth or 0, self._sourceHeight or 0
  self:setDestRect(Types.rect(-width / 2, -height / 2, width, height))
end

function StgSpriteObject:setDestRect(rect)
  native.Stg_Sprite_SetDestRect(self.handle, rect.x, rect.y, rect.width, rect.height)
end

-- Animates the object (an enemy or the player) with a sprite animation file: frames, clips, and the rules that
-- pick the clip from its movement and from the values in obj.anim. The stage then shows the right frame every frame, by itself.
-- Returns false if the file is missing or malformed (logged). See docs/scripting/reference/anim-files.md.
--   boss:animate(script.directory() .. "ExRumia.anim")
function StgSpriteObject:animate(path) return native.Stg_Animation_Attach(self.handle, path) ~= 0 end

-- Stops animating the object: it keeps the frame it shows.
function StgSpriteObject:stopAnimating() native.Stg_Animation_Detach(self.handle) end

-- The values the object's animation rules read, by name: boss.anim.concentrate = true (true and false count as 1 and 0; unset is 0).
-- anim:isPlaying(clip) tells whether that clip shows now.
local Anim = {}
function Anim.__index(self, key)
  if key == "isPlaying" then return Anim.isPlaying end
  return rawget(self, "_values")[key]
end
function Anim.__newindex(self, key, value)
  rawget(self, "_values")[key] = value
  local number = if value == true then 1 elseif value == false or value == nil then 0 else value
  native.Stg_Animation_Set(rawget(self, "_handle"), key, number)
end
function Anim.isPlaying(self, clip) return native.Stg_Animation_IsPlaying(rawget(self, "_handle"), clip) ~= 0 end

property(StgSpriteObject, "anim", function(self)
  local anim = rawget(self, "_anim")
  if not anim then
    anim = setmetatable({ _handle = self.handle, _values = {} }, Anim)
    rawset(self, "_anim", anim)
  end
  return anim
end)

return StgSpriteObject
