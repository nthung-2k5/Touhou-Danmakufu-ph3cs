--!strict
-- A player bomb's damage area (the old ObjSpell): invisible; hurts the enemies it overlaps and, unless told otherwise, erases the enemy
-- shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.
local StgObject = require("@std/stgobject")

export type SpellArea = StgObject.StgObject & {
  --- Damage per frame to an enemy inside the area.
  damage: number,
  --- Whether enemy shots in the area are erased (on by default).
  eraseShot: boolean,
  --- The circle, in playfield coordinates; valid for this frame only.
  setCircle: (self: SpellArea, x: number, y: number, radius: number) -> (),
}

local SpellArea = {}
--- nil if the stage cannot make another.
function SpellArea.create(): SpellArea? return nil end
return SpellArea
