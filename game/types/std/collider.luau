--!strict
-- Hit shapes to attach to an enemy or the player (enemy:collider{...}, player:collider{...}). Attached once, they follow the object
-- as it moves (they do not turn with it): nothing has to be registered again every frame. Offsets are from the object's position.
--
--     boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
--     player:collider { hitbox = Collider.circle(1), graze = 20 }
--
-- Errors: a shape of an unknown kind raises an error; so does a player hitbox that is not a circle.

export type Shape = {
  kind: string,
  x: number?,
  y: number?,
  radius: number?,
  width: number?,
  height: number?,
  angle: number?,
  cornerRadius: number?,
  x1: number?,
  y1: number?,
  x2: number?,
  y2: number?,
}

--- An enemy's shapes: `hurtbox` meets the player's shots and spells, `body` the player, `both` either. Each is a shape or a list.
export type EnemySpec = {
  hurtbox: (Shape | { Shape })?,
  body: (Shape | { Shape })?,
  both: (Shape | { Shape })?,
}

--- The player's hit circle (or circles) and how far beyond it a bullet grazes.
export type PlayerSpec = {
  hitbox: Shape | { Shape },
  graze: number?,
}

local Collider = {}
--- A circle of `radius` at (offsetX, offsetY) from the object (0, 0 by default).
function Collider.circle(radius: number, offsetX: number?, offsetY: number?): Shape return nil :: any end
--- A rectangle centred at (offsetX, offsetY); `width` runs along `angle` (degrees); `cornerRadius` rounds its corners.
function Collider.rect(width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?): Shape
  return nil :: any
end
--- Everything within `radius` of the segment (x1, y1)-(x2, y2), in offsets from the object.
function Collider.capsule(x1: number, y1: number, x2: number, y2: number, radius: number): Shape return nil :: any end
--- Which side an enemy's shape meets.
Collider.ROUTE_BOTH = 0
Collider.ROUTE_SHOTS = 1
Collider.ROUTE_PLAYER = 2
--- Replaces the shapes attached to an enemy (scripts use enemy:collider).
function Collider.applyToEnemy(handle: number, spec: EnemySpec): () end
return Collider
