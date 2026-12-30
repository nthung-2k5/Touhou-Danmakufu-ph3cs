--!strict
-- Rectangles {x, y, width, height} (Types.rect), as the C# RectF has them: ways to make one, its edges, and moving, growing and
-- testing it. Every function gives a new table and leaves the one it was given alone.
--
--     sprite.destRect = Rect.centered(64, 64)                       -- -32, -32, 64, 64: centred on the object's position
--     sprite.destRect = System.screenRect()                         -- the whole screen (on a full-window layer such as "overlay")
--     sprite.sourceRect = Rect.offset(Rect.fromSize(32, 32), 32 * frameIndex, 0)   -- one frame of a strip
local Types = require("@std/core/types")

local Rect = {}

--- {x, y, width, height} (the same as Types.rect).
function Rect.new(x: number, y: number, width: number, height: number): Types.Rect return nil :: any end
--- The old script API's convention: left, top, right, bottom (the same as Types.rectFromLTRB).
function Rect.fromLTRB(left: number, top: number, right: number, bottom: number): Types.Rect return nil :: any end
--- 0, 0, width, height: from the origin, right and down.
function Rect.fromSize(width: number, height: number): Types.Rect return nil :: any end
--- A rectangle of that size centred on the origin: -width/2, -height/2, width, height. As a sprite's destRect it centres the picture on the object's position.
function Rect.centered(width: number, height: number): Types.Rect return nil :: any end
--- A rectangle of that size centred on (x, y).
function Rect.fromCenter(x: number, y: number, width: number, height: number): Types.Rect return nil :: any end
--- The right edge: x + width (the left one is rect.x).
function Rect.right(rect: Types.Rect): number return 0 end
--- The bottom edge: y + height (the top one is rect.y).
function Rect.bottom(rect: Types.Rect): number return 0 end
--- The middle of the rectangle, as two numbers x, y.
function Rect.center(rect: Types.Rect): (number, number) return 0, 0 end
--- True if the point is inside (the left and top edges count, the right and bottom ones do not).
function Rect.contains(rect: Types.Rect, x: number, y: number): boolean return false end
--- True if the two rectangles overlap (touching edges do not).
function Rect.intersects(a: Types.Rect, b: Types.Rect): boolean return false end
--- The same rectangle moved by dx, dy.
function Rect.offset(rect: Types.Rect, dx: number, dy: number): Types.Rect return nil :: any end
--- Larger by dx on the left and right and dy on the top and bottom (dy defaults to dx; smaller if negative), around the same centre.
function Rect.inflate(rect: Types.Rect, dx: number, dy: number?): Types.Rect return nil :: any end
--- Position and size times `factor`.
function Rect.scale(rect: Types.Rect, factor: number): Types.Rect return nil :: any end

return Rect
