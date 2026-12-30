-- Rectangles {x, y, width, height} (Types.rect), as the C# RectF has them: ways to make one, its edges, and moving, growing and
-- testing it. Every function gives a new table and leaves the one it was given alone.
--
--   sprite.destRect = Rect.centered(64, 64)                       -- -32, -32, 64, 64: centred on the object's position
--   sprite.destRect = System.screenRect()                         -- the whole screen (on a full-window layer such as "overlay")
--   sprite.sourceRect = Rect.offset(Rect.fromSize(32, 32), 32 * frameIndex, 0)   -- one frame of a strip
local Types = require("@std/core/types")

local Rect = {}

-- {x, y, width, height} (the same as Types.rect).
Rect.new = Types.rect

-- The old script API's convention: left, top, right, bottom (the same as Types.rectFromLTRB).
Rect.fromLTRB = Types.rectFromLTRB

-- 0, 0, width, height: from the origin, right and down.
function Rect.fromSize(width, height) return Types.rect(0, 0, width, height) end

-- A rectangle of that size centred on the origin: -width/2, -height/2, width, height. As a sprite's destRect it centres the picture
-- on the object's position.
function Rect.centered(width, height) return Types.rect(-width / 2, -height / 2, width, height) end

-- A rectangle of that size centred on (x, y).
function Rect.fromCenter(x, y, width, height) return Types.rect(x - width / 2, y - height / 2, width, height) end

-- The right edge: x + width (the left one is rect.x).
function Rect.right(rect) return rect.x + rect.width end

-- The bottom edge: y + height (the top one is rect.y).
function Rect.bottom(rect) return rect.y + rect.height end

-- The middle of the rectangle, as two numbers x, y.
function Rect.center(rect) return rect.x + rect.width / 2, rect.y + rect.height / 2 end

-- True if the point is inside (the left and top edges count, the right and bottom ones do not).
function Rect.contains(rect, x, y)
  return x >= rect.x and x < rect.x + rect.width and y >= rect.y and y < rect.y + rect.height
end

-- True if the two rectangles overlap (touching edges do not).
function Rect.intersects(a, b)
  return b.x < a.x + a.width and a.x < b.x + b.width and b.y < a.y + a.height and a.y < b.y + b.height
end

-- The same rectangle moved by dx, dy.
function Rect.offset(rect, dx, dy) return Types.rect(rect.x + dx, rect.y + dy, rect.width, rect.height) end

-- Larger by dx on the left and right and dy on the top and bottom (dy defaults to dx; smaller if negative), around the same centre.
function Rect.inflate(rect, dx, dy)
  dy = dy or dx
  return Types.rect(rect.x - dx, rect.y - dy, rect.width + 2 * dx, rect.height + 2 * dy)
end

-- Position and size times `factor`.
function Rect.scale(rect, factor) return Types.rect(rect.x * factor, rect.y * factor, rect.width * factor, rect.height * factor) end

return Rect
