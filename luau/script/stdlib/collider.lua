-- Hit shapes to attach to an enemy or the player (enemy:collider{...}, player:collider{...}). Attached once, they follow the object
-- as it moves (they do not turn with it): nothing has to be registered again every frame. Offsets are from the object's position.
--
--   boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }
--   fairy:collider{ both = { Collider.circle(12), Collider.circle(8, 0, -14) } }
local Collider = {}

-- A circle of `radius` at (offsetX, offsetY) from the object (0, 0 by default).
function Collider.circle(radius, offsetX, offsetY)
  return { kind = "circle", radius = radius, x = offsetX or 0, y = offsetY or 0 }
end

-- A rectangle centred at (offsetX, offsetY); `width` runs along `angle` (degrees); `cornerRadius` rounds its corners.
function Collider.rect(width, height, offsetX, offsetY, angle, cornerRadius)
  return {
    kind = "rect", width = width, height = height, x = offsetX or 0, y = offsetY or 0, angle = angle or 0,
    cornerRadius = cornerRadius or 0,
  }
end

-- Everything within `radius` of the segment (x1, y1)-(x2, y2), in offsets from the object.
function Collider.capsule(x1, y1, x2, y2, radius)
  return { kind = "capsule", x1 = x1, y1 = y1, x2 = x2, y2 = y2, radius = radius }
end

-- Which side an enemy's shape meets (the route of Stg_Enemy_AddCollider*)
Collider.ROUTE_BOTH = 0
Collider.ROUTE_SHOTS = 1  -- the player's shots and spells: where the enemy can be hurt
Collider.ROUTE_PLAYER = 2 -- the player's body: where touching the enemy hurts the player

local function addEnemyShape(handle, route, shape)
  local kind = shape.kind
  if kind == "circle" then
    native.Stg_Enemy_AddColliderCircle(handle, route, shape.x, shape.y, shape.radius)
  elseif kind == "rect" then
    native.Stg_Enemy_AddColliderRect(handle, route, shape.x, shape.y, shape.width, shape.height, shape.angle, shape.cornerRadius)
  elseif kind == "capsule" then
    native.Stg_Enemy_AddColliderCapsule(handle, route, shape.x1, shape.y1, shape.x2, shape.y2, shape.radius)
  else
    error("not a collider shape: " .. tostring(kind), 3)
  end
end

-- A shape, or a list of shapes, as a list.
local function shapes(value)
  if value == nil then return {} end
  if value.kind ~= nil then return { value } end
  return value
end

-- Replaces the shapes attached to an enemy (see Enemy:collider).
function Collider.applyToEnemy(handle, spec)
  native.Stg_Enemy_ClearColliders(handle)
  for _, shape in ipairs(shapes(spec.both)) do addEnemyShape(handle, Collider.ROUTE_BOTH, shape) end
  for _, shape in ipairs(shapes(spec.hurtbox)) do addEnemyShape(handle, Collider.ROUTE_SHOTS, shape) end
  for _, shape in ipairs(shapes(spec.body)) do addEnemyShape(handle, Collider.ROUTE_PLAYER, shape) end
end

return Collider
