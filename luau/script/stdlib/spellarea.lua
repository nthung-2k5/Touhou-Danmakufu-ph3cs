-- A player bomb's damage area (the old ObjSpell): invisible; hurts the enemies it overlaps and, unless told otherwise, erases the
-- enemy shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.
local Class = require("@std/class")
local StgObject = require("@std/stgobject")

local SpellArea = Class.define(StgObject)

local property = Class.property

-- Nil if the stage cannot make another.
function SpellArea.create()
  local handle = native.Stg_Spell_Create()
  if handle < 0 then return nil end
  local area = StgObject.wrap(SpellArea, handle)
  area._eraseShot = true
  return area
end

-- Damage per frame to an enemy inside the area (ObjSpell_SetDamage).
property(SpellArea, "damage",
  function(self) return self._damage end,
  function(self, value)
    self._damage = value
    native.Stg_Spell_SetDamage(self.handle, value)
  end)

-- Whether enemy shots in the area are erased (ObjSpell_SetEraseShot; on by default).
property(SpellArea, "eraseShot",
  function(self) return self._eraseShot end,
  function(self, value)
    self._eraseShot = value
    native.Stg_Spell_SetEraseShot(self.handle, value and 1 or 0)
  end)

-- ObjSpell_SetIntersectionCircle, in playfield coordinates; valid for this frame only.
function SpellArea:setCircle(x, y, radius) native.Stg_Spell_SetIntersectionCircle(self.handle, x, y, radius) end

return SpellArea
