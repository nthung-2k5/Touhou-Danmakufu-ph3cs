--!strict
-- Do two shapes overlap? The tests of the old language's IsIntersected_<shape>_<shape> functions, with the same arguments in the same
-- order: a point is x, y; a circle x, y, radius; an ellipse x, y, radiusX, radiusY; a line x1, y1, x2, y2, width (a width of 1 or less
-- is a plain segment); a regular polygon x, y, radius, sides, angle (degrees: where the first corner is); a polygon is a list of
-- corners, each {x, y} or {x = x, y = y}. Plus the distances and headings between objects.
--
--     if Geometry.circleCircle(player.x, player.y, 4, boss.x, boss.y, 32) then player:kill() end
local Geometry = {}

--- IsIntersected_Point_Polygon: is the point inside the polygon?
function Geometry.pointPolygon(px: number, py: number, polygon: { any }): boolean return false end
--- IsIntersected_Point_Circle: is the point inside the circle?
function Geometry.pointCircle(px: number, py: number, cx: number, cy: number, radius: number): boolean return false end
--- IsIntersected_Point_Ellipse: is the point inside the ellipse?
function Geometry.pointEllipse(px: number, py: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean return false end
--- IsIntersected_Point_Line: is the point on the line of that width?
function Geometry.pointLine(px: number, py: number, x1: number, y1: number, x2: number, y2: number, width: number): boolean return false end
--- IsIntersected_Point_RegularPolygon: is the point inside the regular polygon?
function Geometry.pointRegularPolygon(px: number, py: number, x: number, y: number, radius: number, sides: number, angle: number): boolean return false end

--- IsIntersected_Circle_Polygon: do the circle and the polygon overlap?
function Geometry.circlePolygon(cx: number, cy: number, radius: number, polygon: { any }): boolean return false end
--- IsIntersected_Circle_Circle: do the two circles overlap?
function Geometry.circleCircle(x1: number, y1: number, r1: number, x2: number, y2: number, r2: number): boolean return false end
--- IsIntersected_Circle_Ellipse: do the circle and the ellipse overlap?
function Geometry.circleEllipse(cx: number, cy: number, radius: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean return false end
--- IsIntersected_Circle_RegularPolygon: do the circle and the regular polygon overlap?
function Geometry.circleRegularPolygon(cx: number, cy: number, radius: number, x: number, y: number, polygonRadius: number, sides: number, angle: number): boolean return false end

--- IsIntersected_Line_Polygon: do the line and the polygon overlap?
function Geometry.linePolygon(x1: number, y1: number, x2: number, y2: number, width: number, polygon: { any }): boolean return false end
--- IsIntersected_Line_Circle: do the line and the circle overlap?
function Geometry.lineCircle(x1: number, y1: number, x2: number, y2: number, width: number, cx: number, cy: number, radius: number): boolean return false end
--- IsIntersected_Line_Ellipse: do the line and the ellipse overlap?
function Geometry.lineEllipse(x1: number, y1: number, x2: number, y2: number, width: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean return false end
--- IsIntersected_Line_Line: do the two lines overlap?
function Geometry.lineLine(ax1: number, ay1: number, ax2: number, ay2: number, aWidth: number, bx1: number, by1: number, bx2: number, by2: number, bWidth: number): boolean return false end
--- IsIntersected_Line_RegularPolygon: do the line and the regular polygon overlap?
function Geometry.lineRegularPolygon(x1: number, y1: number, x2: number, y2: number, width: number, x: number, y: number, radius: number, sides: number, angle: number): boolean return false end

--- IsIntersected_Polygon_Polygon: do the two polygons overlap?
function Geometry.polygonPolygon(a: { any }, b: { any }): boolean return false end
--- IsIntersected_Polygon_Ellipse: do the polygon and the ellipse overlap?
function Geometry.polygonEllipse(polygon: { any }, ex: number, ey: number, radiusX: number, radiusY: number): boolean return false end
--- IsIntersected_Polygon_RegularPolygon: do the polygon and the regular polygon overlap?
function Geometry.polygonRegularPolygon(polygon: { any }, x: number, y: number, radius: number, sides: number, angle: number): boolean return false end

--- GetObjectDistance / GetObjectDistanceSq: between two objects (of the stage or drawn ones), in the plane.
function Geometry.objectDistance(a: any, b: any): number return 0 end
--- GetObjectDistanceSq: the square of objectDistance (cheaper, for comparing).
function Geometry.objectDistanceSq(a: any, b: any): number return 0 end
--- GetObjectDeltaAngle: the heading from the first object to the second, in degrees.
function Geometry.objectDeltaAngle(from: any, to: any): number return 0 end
--- GetAngleToPlayer: the heading from an object to the player, in degrees.
function Geometry.angleToPlayer(object: any): number return 0 end

return Geometry
