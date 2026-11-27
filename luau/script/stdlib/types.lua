-- Plain value helpers: rectangles, colours and 3D vectors are tables with named fields.
local Types = {}

-- A rectangle {x, y, width, height}.
function Types.rect(x, y, width, height) return { x = x, y = y, width = width, height = height } end

-- The old script API's rectangle convention: left, top, right, bottom.
function Types.rectFromLTRB(left, top, right, bottom)
  return { x = left, y = top, width = right - left, height = bottom - top }
end

-- A colour {r, g, b}, each 0-255.
function Types.rgb(r, g, b) return { r = r, g = g, b = b } end

-- A vector {x, y, z}; z defaults to 0.
function Types.vec3(x, y, z) return { x = x, y = y or 0, z = z or 0 } end

-- Rounds half to even, as the host's Math.Round does (math.floor(x + 0.5) rounds halves up).
function Types.roundEven(value)
  local floor = math.floor(value)
  local fraction = value - floor
  if fraction < 0.5 then return floor end
  if fraction > 0.5 then return floor + 1 end
  return floor % 2 == 0 and floor or floor + 1
end

-- Cuts the fraction off (towards zero), as a cast to an integer does.
function Types.truncate(value)
  if value >= 0 then return math.floor(value) end
  return math.ceil(value)
end

function Types.clamp(value, low, high)
  if value < low then return low end
  if value > high then return high end
  return value
end

return Types
