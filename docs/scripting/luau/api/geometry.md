# @std/math/geometry

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/math/geometry")`

Do two shapes overlap? The tests of the old language's IsIntersected_&lt;shape>_&lt;shape> functions, with the same arguments in the same
order: a point is x, y; a circle x, y, radius; an ellipse x, y, radiusX, radiusY; a line x1, y1, x2, y2, width (a width of 1 or less
is a plain segment); a regular polygon x, y, radius, sides, angle (degrees: where the first corner is); a polygon is a list of
corners, each {x, y} or {x = x, y = y}. Plus the distances and headings between objects.

```lua
if Geometry.circleCircle(player.x, player.y, 4, boss.x, boss.y, 32) then player:kill() end
```

## Functions

- `Geometry.pointPolygon(px: number, py: number, polygon: { any }): boolean` - IsIntersected_Point_Polygon: is the point inside the polygon?
- `Geometry.pointCircle(px: number, py: number, cx: number, cy: number, radius: number): boolean` - IsIntersected_Point_Circle: is the point inside the circle?
- `Geometry.pointEllipse(px: number, py: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Point_Ellipse: is the point inside the ellipse?
- `Geometry.pointLine(px: number, py: number, x1: number, y1: number, x2: number, y2: number, width: number): boolean` - IsIntersected_Point_Line: is the point on the line of that width?
- `Geometry.pointRegularPolygon(px: number, py: number, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Point_RegularPolygon: is the point inside the regular polygon?
- `Geometry.circlePolygon(cx: number, cy: number, radius: number, polygon: { any }): boolean` - IsIntersected_Circle_Polygon: do the circle and the polygon overlap?
- `Geometry.circleCircle(x1: number, y1: number, r1: number, x2: number, y2: number, r2: number): boolean` - IsIntersected_Circle_Circle: do the two circles overlap?
- `Geometry.circleEllipse(cx: number, cy: number, radius: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Circle_Ellipse: do the circle and the ellipse overlap?
- `Geometry.circleRegularPolygon(cx: number, cy: number, radius: number, x: number, y: number, polygonRadius: number, sides: number, angle: number): boolean` - IsIntersected_Circle_RegularPolygon: do the circle and the regular polygon overlap?
- `Geometry.linePolygon(x1: number, y1: number, x2: number, y2: number, width: number, polygon: { any }): boolean` - IsIntersected_Line_Polygon: do the line and the polygon overlap?
- `Geometry.lineCircle(x1: number, y1: number, x2: number, y2: number, width: number, cx: number, cy: number, radius: number): boolean` - IsIntersected_Line_Circle: do the line and the circle overlap?
- `Geometry.lineEllipse(x1: number, y1: number, x2: number, y2: number, width: number, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Line_Ellipse: do the line and the ellipse overlap?
- `Geometry.lineLine(ax1: number, ay1: number, ax2: number, ay2: number, aWidth: number, bx1: number, by1: number, bx2: number, by2: number, bWidth: number): boolean` - IsIntersected_Line_Line: do the two lines overlap?
- `Geometry.lineRegularPolygon(x1: number, y1: number, x2: number, y2: number, width: number, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Line_RegularPolygon: do the line and the regular polygon overlap?
- `Geometry.polygonPolygon(a: { any }, b: { any }): boolean` - IsIntersected_Polygon_Polygon: do the two polygons overlap?
- `Geometry.polygonEllipse(polygon: { any }, ex: number, ey: number, radiusX: number, radiusY: number): boolean` - IsIntersected_Polygon_Ellipse: do the polygon and the ellipse overlap?
- `Geometry.polygonRegularPolygon(polygon: { any }, x: number, y: number, radius: number, sides: number, angle: number): boolean` - IsIntersected_Polygon_RegularPolygon: do the polygon and the regular polygon overlap?
- `Geometry.objectDistance(a: any, b: any): number` - GetObjectDistance / GetObjectDistanceSq: between two objects (of the stage or drawn ones), in the plane.
- `Geometry.objectDistanceSq(a: any, b: any): number` - GetObjectDistanceSq: the square of objectDistance (cheaper, for comparing).
- `Geometry.objectDeltaAngle(from: any, to: any): number` - GetObjectDeltaAngle: the heading from the first object to the second, in degrees.
- `Geometry.angleToPlayer(object: any): number` - GetAngleToPlayer: the heading from an object to the player, in degrees.
