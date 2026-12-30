-- Where the bullets of one fire go: their count and angles (added to the motion's angle), and how far from the fire point they
-- start. Every shape can `stack` copies of each bullet, each `stackSpeed` faster than the one before.
--
--   Shape.ring{ n = 24 }                    -- 24 bullets 15 degrees apart
--   Shape.spread{ n = 5, arc = 60 }         -- 5 bullets from -30 to +30 degrees
--   Shape.ring{ n = 12, stack = 3, stackSpeed = 0.5, radius = 16 }
local Shape = {}
Shape.__index = Shape

local SINGLE, RING, SPREAD = 0, 1, 2

local function make(kind, options, ways)
  options = options or {}
  local stack = options.stack or 1
  assert(type(ways) == "number" and ways >= 1 and ways % 1 == 0, "a shape needs a whole number n of at least 1")
  assert(stack >= 1 and stack % 1 == 0, "stack must be a whole number of at least 1")
  return setmetatable({
    kind = kind,
    ways = ways,
    arc = options.arc or 0,
    angle = options.angle or 0,
    radius = options.radius or 0,
    stack = stack,
    stackSpeed = options.stackSpeed or 0,
  }, Shape)
end

-- One bullet (the default), turned by `angle`.
function Shape.single(options) return make(SINGLE, options, 1) end
-- `n` bullets evenly around a circle, the first at `angle`.
function Shape.ring(options) return make(RING, options, options.n) end
-- `n` bullets fanned over `arc` degrees, centred on `angle`.
function Shape.spread(options) return make(SPREAD, options, options.n) end

-- How many bullets one fire makes.
function Shape:count() return self.ways * self.stack end

-- (internal) Appends the shape to a bullet description.
function Shape:_encode(out)
  local n = #out
  out[n + 1], out[n + 2], out[n + 3], out[n + 4] = self.kind, self.ways, self.arc, self.angle
  out[n + 5], out[n + 6], out[n + 7] = self.radius, self.stack, self.stackSpeed
end

Shape.SINGLE = Shape.single()

return Shape
