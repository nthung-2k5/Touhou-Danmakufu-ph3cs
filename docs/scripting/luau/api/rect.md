# @std/core/rect

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/rect")`

Rectangles {x, y, width, height} (Types.rect), as the C# RectF has them: ways to make one, its edges, and moving, growing and
testing it. Every function gives a new table and leaves the one it was given alone.

```lua
sprite.destRect = Rect.centered(64, 64)                       -- -32, -32, 64, 64: centred on the object's position
sprite.destRect = System.screenRect()                         -- the whole screen (on a full-window layer such as "overlay")
sprite.sourceRect = Rect.offset(Rect.fromSize(32, 32), 32 * frameIndex, 0)   -- one frame of a strip
```

## Functions

- `Rect.new(x: number, y: number, width: number, height: number): Types.Rect` - {x, y, width, height} (the same as Types.rect).
- `Rect.fromLTRB(left: number, top: number, right: number, bottom: number): Types.Rect` - The old script API's convention: left, top, right, bottom (the same as Types.rectFromLTRB).
- `Rect.fromSize(width: number, height: number): Types.Rect` - 0, 0, width, height: from the origin, right and down.
- `Rect.centered(width: number, height: number): Types.Rect` - A rectangle of that size centred on the origin: -width/2, -height/2, width, height. As a sprite's destRect it centres the picture on the object's position.
- `Rect.fromCenter(x: number, y: number, width: number, height: number): Types.Rect` - A rectangle of that size centred on (x, y).
- `Rect.right(rect: Types.Rect): number` - The right edge: x + width (the left one is rect.x).
- `Rect.bottom(rect: Types.Rect): number` - The bottom edge: y + height (the top one is rect.y).
- `Rect.center(rect: Types.Rect): (number, number)` - The middle of the rectangle, as two numbers x, y.
- `Rect.contains(rect: Types.Rect, x: number, y: number): boolean` - True if the point is inside (the left and top edges count, the right and bottom ones do not).
- `Rect.intersects(a: Types.Rect, b: Types.Rect): boolean` - True if the two rectangles overlap (touching edges do not).
- `Rect.offset(rect: Types.Rect, dx: number, dy: number): Types.Rect` - The same rectangle moved by dx, dy.
- `Rect.inflate(rect: Types.Rect, dx: number, dy: number?): Types.Rect` - Larger by dx on the left and right and dy on the top and bottom (dy defaults to dx; smaller if negative), around the same centre.
- `Rect.scale(rect: Types.Rect, factor: number): Types.Rect` - Position and size times `factor`.
