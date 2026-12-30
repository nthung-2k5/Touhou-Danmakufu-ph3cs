-- Random numbers inside a bullet description: each bullet draws its own from the stage's random generator when it is fired (so
-- replays stay the same), instead of one number picked when the description is built.
--
--   Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }
local Rng = {}

local RANGE = {}
RANGE.__index = RANGE

-- A number in [min, max], drawn per bullet.
function Rng.range(min, max)
  assert(type(min) == "number" and type(max) == "number", "Rng.range needs two numbers")
  return setmetatable({ min = min, max = max }, RANGE)
end

-- An angle in [0, 360], drawn per bullet.
function Rng.angle() return Rng.range(0, 360) end

-- True for what Rng.range made.
function Rng.isRange(value) return getmetatable(value) == RANGE end

return Rng
