-- Do two shapes overlap? The tests of the old language's IsIntersected_<shape>_<shape> functions, with the same arguments in the same
-- order:
--   point             x, y
--   circle            x, y, radius
--   ellipse           x, y, radiusX, radiusY
--   line              x1, y1, x2, y2, width   (a width of 1 or less is a plain segment)
--   regular polygon   x, y, radius, sides, angle   (angle in degrees: where the first corner is)
--   polygon           a list of corners, each {x, y} or {x = x, y = y}
-- Plus the distances and headings between objects (GetObjectDistance, GetObjectDeltaAngle, GetAngleToPlayer).
local Geometry = {}

local PI = math.pi
local TAU = PI * 2
local TO_RAD = PI / 180
local TO_DEG = 180 / PI

local function sq(x) return x * x end

-- ---- helpers ----

-- A list of corners as {x, y} pairs.
local function corners(list)
  local result = {}
  for i = 1, #list do
    local p = list[i]
    result[i] = { p.x or p[1], p.y or p[2] }
  end
  return result
end

-- The corners of the rectangle a thick line covers (or its two ends when it is thin).
local function lineCorners(x1, y1, x2, y2, width)
  local dx, dy = x2 - x1, y2 - y1
  local length = math.sqrt(dx * dx + dy * dy)
  if math.abs(width) <= 1 or length == 0 then return { { x1, y1 }, { x2, y2 } } end
  local k = width / length * 0.5
  local nx, ny = dy * k, -dx * k
  return { { x1 + nx, y1 + ny }, { x2 + nx, y2 + ny }, { x2 - nx, y2 - ny }, { x1 - nx, y1 - ny } }
end

-- The corners of a regular polygon (the angle in radians here).
local function regularCorners(x, y, radius, sides, angle)
  local result = {}
  local step = TAU / sides
  for i = 0, sides - 1 do
    local a = angle + i * step
    result[i + 1] = { x + radius * math.cos(a), y + radius * math.sin(a) }
  end
  return result
end

-- ---- tests on corners ----

local function pointInPolygon(px, py, v)
  if #v < 2 then return false end
  local minX, maxX, minY, maxY = math.huge, -math.huge, math.huge, -math.huge
  for i = 1, #v do
    local c = v[i]
    minX, maxX = math.min(minX, c[1]), math.max(maxX, c[1])
    minY, maxY = math.min(minY, c[2]), math.max(maxY, c[2])
  end
  if px < minX or px > maxX or py < minY or py > maxY then return false end
  local inside = false
  local count = #v
  for i = 1, count do
    local a, b = v[i], v[i % count + 1]
    if (a[2] > py) ~= (b[2] > py) then
      if px < (b[1] - a[1]) * (py - a[2]) / (b[2] - a[2]) + a[1] then inside = not inside end
    end
  end
  return inside
end

local function segmentCircle(x1, y1, x2, y2, cx, cy, radius)
  local dx, dy = x2 - x1, y2 - y1
  local lengthSq = dx * dx + dy * dy
  local t = 0
  if lengthSq > 0 then
    t = ((cx - x1) * dx + (cy - y1) * dy) / lengthSq
    if t < 0 then t = 0 elseif t > 1 then t = 1 end
  end
  return sq(x1 + dx * t - cx) + sq(y1 + dy * t - cy) <= radius * radius
end

local function segmentEllipse(x1, y1, x2, y2, ex, ey, a, b)
  x1, y1, x2, y2 = x1 - ex, y1 - ey, x2 - ex, y2 - ey
  local dx, dy = x2 - x1, y2 - y1
  local ia2, ib2 = 1 / (a * a), 1 / (b * b)
  local qa = dx * dx * ia2 + dy * dy * ib2
  local qb = 2 * x1 * dx * ia2 + 2 * y1 * dy * ib2
  local qc = x1 * x1 * ia2 + y1 * y1 * ib2 - 1
  local det = qb * qb - 4 * qa * qc
  if det == 0 then
    local t = -qb / (2 * qa)
    return t >= 0 and t <= 1
  elseif det > 0 then
    local root = math.sqrt(det)
    local t1, t2 = (-qb + root) / (2 * qa), (-qb - root) / (2 * qa)
    return (t1 >= 0 and t1 <= 1) or (t2 >= 0 and t2 <= 1)
  end
  return false
end

-- Whether (px, py) lies on the segment from (x1, y1) to (x2, y2), a point when its ends are the same
local function pointOnSegment(px, py, x1, y1, x2, y2)
  if (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1) ~= 0 then return false end
  return math.min(x1, x2) <= px and px <= math.max(x1, x2) and math.min(y1, y2) <= py and py <= math.max(y1, y2)
end

-- Where they meet is a1 + s * (a2 - a1) = b1 + t * (b2 - b1). s and t are fractions over the same denominator, and their
-- numerators are compared with it instead of dividing first: a touch at an end (s or t exactly 0 or 1) would otherwise be lost
-- to rounding now and then. For whole-number coordinates the test is exact.
local function segmentSegment(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2)
  local dx1, dy1 = ax2 - ax1, ay2 - ay1
  local dx2, dy2 = bx2 - bx1, by2 - by1
  local det = dx1 * dy2 - dx2 * dy1
  if det == 0 then
    -- parallel: they touch only if they lie on one line and their spans overlap
    local lengthSq = dx1 * dx1 + dy1 * dy1
    if lengthSq == 0 then return pointOnSegment(ax1, ay1, bx1, by1, bx2, by2) end
    if (bx1 - ax1) * dy1 - (by1 - ay1) * dx1 ~= 0 then return false end
    local n1 = (bx1 - ax1) * dx1 + (by1 - ay1) * dy1
    local n2 = (bx2 - ax1) * dx1 + (by2 - ay1) * dy1
    return math.max(n1, n2) >= 0 and math.min(n1, n2) <= lengthSq
  end
  local wx, wy = ax1 - bx1, ay1 - by1
  local s = dx2 * wy - dy2 * wx -- times det
  local t = dx1 * wy - dy1 * wx
  if det < 0 then det, s, t = -det, -s, -t end
  return s >= 0 and s <= det and t >= 0 and t <= det
end

local function polygonSegment(v, x1, y1, x2, y2)
  if #v < 2 then return false end
  if pointInPolygon(x1, y1, v) or pointInPolygon(x2, y2, v) then return true end
  local count = #v
  for i = 1, count do
    local a, b = v[i], v[i % count + 1]
    if segmentSegment(x1, y1, x2, y2, a[1], a[2], b[1], b[2]) then return true end
  end
  return false
end

local function polygonCircle(v, cx, cy, radius)
  if #v < 2 then return false end
  if pointInPolygon(cx, cy, v) then return true end
  local count = #v
  for i = 1, count do
    local a, b = v[i], v[i % count + 1]
    if segmentCircle(a[1], a[2], b[1], b[2], cx, cy, radius) then return true end
  end
  return false
end

local function polygonEllipse(v, ex, ey, a, b)
  if #v < 2 then return false end
  if pointInPolygon(ex, ey, v) then return true end
  local count = #v
  for i = 1, count do
    local p, q = v[i], v[i % count + 1]
    if segmentEllipse(p[1], p[2], q[1], q[2], ex, ey, a, b) then return true end
  end
  return false
end

-- Separating axis test: right for convex shapes.
local function polygonPolygon(v1, v2)
  if #v1 < 2 or #v2 < 2 then return false end
  for _, polygon in ipairs({ v1, v2 }) do
    local count = #polygon
    for i = 1, count do
      local p1, p2 = polygon[i], polygon[i % count + 1]
      local dx, dy = p1[1] - p2[1], p2[2] - p1[2]
      local minA, maxA, minB, maxB = math.huge, -math.huge, math.huge, -math.huge
      for _, c in ipairs(v1) do
        local projection = dy * c[1] + dx * c[2]
        minA, maxA = math.min(minA, projection), math.max(maxA, projection)
      end
      for _, c in ipairs(v2) do
        local projection = dy * c[1] + dx * c[2]
        minB, maxB = math.min(minB, projection), math.max(maxB, projection)
      end
      if maxA < minB or maxB < minA then return false end
    end
  end
  return true
end

-- ---- point ----

function Geometry.pointPolygon(px, py, polygon) return pointInPolygon(px, py, corners(polygon)) end

function Geometry.pointCircle(px, py, cx, cy, radius) return sq(px - cx) + sq(py - cy) <= radius * radius end

function Geometry.pointEllipse(px, py, ex, ey, a, b) return sq(px - ex) / (a * a) + sq(py - ey) / (b * b) <= 1 end

-- A plain segment has a margin of 2 pixels either side of it.
local function pointSegment(px, py, x1, y1, x2, y2)
  local dx, dy = x2 - x1, y2 - y1
  local dcx, dcy = px - x1, py - y1
  local length = math.sqrt(dx * dx + dy * dy)
  local across = (dx * dcy - dy * dcx) / length
  local along = (dx * dcx + dy * dcy) / length
  return along >= 0 and along <= length and math.abs(across) <= 2
end

function Geometry.pointLine(px, py, x1, y1, x2, y2, width)
  if math.abs(width) <= 1 then return pointSegment(px, py, x1, y1, x2, y2) end
  return pointInPolygon(px, py, lineCorners(x1, y1, x2, y2, width))
end

local function pointRegularPolygon(px, py, x, y, radius, sides, angle)
  if angle ~= 0 then
    local s, c = math.sin(-angle), math.cos(-angle)
    local rx, ry = px - x, py - y
    px, py = x + rx * c - ry * s, y + rx * s + ry * c
  end
  local half = PI / sides
  local dx, dy = px - x, py - y
  local distance = math.sqrt(dx * dx + dy * dy)
  if distance > radius then return false end
  local apothem = radius * math.cos(half)
  if distance <= apothem then return true end
  local theta = math.fmod(math.atan2(dy, dx) % TAU, 2 * half)
  return distance <= apothem / math.cos(theta - half)
end

function Geometry.pointRegularPolygon(px, py, x, y, radius, sides, angle)
  return pointRegularPolygon(px, py, x, y, radius, sides, angle * TO_RAD)
end

-- ---- circle ----

function Geometry.circlePolygon(cx, cy, radius, polygon) return polygonCircle(corners(polygon), cx, cy, radius) end

function Geometry.circleCircle(x1, y1, r1, x2, y2, r2) return sq(x1 - x2) + sq(y1 - y2) <= sq(r1 + r2) end

function Geometry.circleEllipse(cx, cy, radius, ex, ey, a, b)
  local dx, dy = ex - cx, ey - cy
  local dx2, dy2 = dx * dx, dy * dy
  local rr = radius * radius
  local ia2, ib2 = 1 / (a * a), 1 / (b * b)
  -- one's centre is inside the other
  if dx2 + dy2 <= rr or dx2 * ia2 + dy2 * ib2 <= 1 then return true end
  local distance = math.sqrt(dx2 + dy2)
  -- nearly round: two circles
  if math.abs(a - b) < 0.1 then return distance <= radius + a end
  local c, s = dx / distance, dy / distance
  -- the point of the ellipse towards the circle is inside the circle, or the point of the circle towards the ellipse is inside it
  local qx, qy = ex - a * c, ey - b * s
  if sq(qx - cx) + sq(qy - cy) <= rr then return true end
  local rx, ry = cx + radius * c - ex, cy + radius * s - ey
  return rx * rx * ia2 + ry * ry * ib2 <= 1
end

function Geometry.circleRegularPolygon(cx, cy, radius, x, y, polygonRadius, sides, angle)
  angle = angle * TO_RAD
  if radius <= 1 then return pointRegularPolygon(cx, cy, x, y, polygonRadius, sides, angle) end
  local step = TAU / sides
  for i = 0, sides - 1 do
    local a = angle + i * step
    local dx, dy = x + polygonRadius * math.cos(a) - cx, y + polygonRadius * math.sin(a) - cy
    local distance = math.sqrt(dx * dx + dy * dy)
    if distance <= radius then return true end
    -- the point of the circle towards that corner is inside the polygon
    if pointRegularPolygon(cx + radius * dx / distance, cy + radius * dy / distance, x, y, polygonRadius, sides, angle) then
      return true
    end
  end
  return false
end

-- ---- line ----

function Geometry.linePolygon(x1, y1, x2, y2, width, polygon)
  return polygonPolygon(lineCorners(x1, y1, x2, y2, width), corners(polygon))
end

function Geometry.lineCircle(x1, y1, x2, y2, width, cx, cy, radius)
  return polygonCircle(lineCorners(x1, y1, x2, y2, width), cx, cy, radius)
end

function Geometry.lineEllipse(x1, y1, x2, y2, width, ex, ey, a, b)
  return polygonEllipse(lineCorners(x1, y1, x2, y2, width), ex, ey, a, b)
end

function Geometry.lineLine(ax1, ay1, ax2, ay2, aWidth, bx1, by1, bx2, by2, bWidth)
  local thickA, thickB = math.abs(aWidth) > 1, math.abs(bWidth) > 1
  if thickA and thickB then
    return polygonPolygon(lineCorners(ax1, ay1, ax2, ay2, aWidth), lineCorners(bx1, by1, bx2, by2, bWidth))
  elseif thickA then
    return polygonSegment(lineCorners(ax1, ay1, ax2, ay2, aWidth), bx1, by1, bx2, by2)
  elseif thickB then
    return polygonSegment(lineCorners(bx1, by1, bx2, by2, bWidth), ax1, ay1, ax2, ay2)
  end
  return segmentSegment(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2)
end

function Geometry.lineRegularPolygon(x1, y1, x2, y2, width, x, y, radius, sides, angle)
  return polygonPolygon(lineCorners(x1, y1, x2, y2, width), regularCorners(x, y, radius, sides, angle * TO_RAD))
end

-- ---- polygon ----

function Geometry.polygonPolygon(a, b) return polygonPolygon(corners(a), corners(b)) end

function Geometry.polygonEllipse(polygon, ex, ey, a, b) return polygonEllipse(corners(polygon), ex, ey, a, b) end

function Geometry.polygonRegularPolygon(polygon, x, y, radius, sides, angle)
  return polygonPolygon(corners(polygon), regularCorners(x, y, radius, sides, angle * TO_RAD))
end

-- ---- between objects ----

-- The position of an object of the stage ({x, y}) or a drawn one ({position}).
local function position(object)
  local p = object.position
  if p then return p.x, p.y end
  return object.x, object.y
end

-- GetObjectDistance / GetObjectDistanceSq: between two objects, in the plane.
function Geometry.objectDistance(a, b)
  local ax, ay = position(a)
  local bx, by = position(b)
  return math.sqrt(sq(ax - bx) + sq(ay - by))
end

function Geometry.objectDistanceSq(a, b)
  local ax, ay = position(a)
  local bx, by = position(b)
  return sq(ax - bx) + sq(ay - by)
end

-- GetObjectDeltaAngle: the heading from the first object to the second, in degrees.
function Geometry.objectDeltaAngle(from, to)
  local fx, fy = position(from)
  local tx, ty = position(to)
  return math.atan2(ty - fy, tx - fx) * TO_DEG
end

-- GetAngleToPlayer: the heading from an object to the player, in degrees.
function Geometry.angleToPlayer(object)
  local player = require("@std/game/player").current()
  local ox, oy = position(object)
  return math.atan2(player.y - oy, player.x - ox) * TO_DEG
end

return Geometry
