--!strict
-- Plain value helpers: rectangles, colours and 3D vectors are tables with named fields.
--
--     sprite.position = Types.vec2(192, 224)
--     sprite.color = Types.rgb(255, 128, 64)
--     sprite.sourceRect = Types.rect(0, 0, 32, 32)   -- x, y, width, height
export type Rect = { x: number, y: number, width: number, height: number }
export type Rgb = { r: number, g: number, b: number }
--- A colour with alpha (0 invisible, 255 opaque).
export type Rgba = { r: number, g: number, b: number, a: number }
--- Where a 2D object is, or its size factor across and down.
export type Vec2 = { x: number, y: number }
export type Vec3 = { x: number, y: number, z: number }
--- Texture coordinates, as 0..1 fractions of the texture's width and height.
export type Uv = { u: number, v: number }

--- A running task (task.spawn, obj:spawn return one); the same as the engine's Task.
export type Task = {
  cancel: (self: Task) -> (),
  isDone: (self: Task) -> boolean,
  requestStop: (self: Task) -> (),
  stopRequested: (self: Task) -> boolean,
  whenStopRequested: (self: Task) -> { poll: () -> boolean },
}

--- Something Flow.await can wait for that is not a number, a task, a signal or a function: done once poll() returns true (the values
--- after it are what the wait returns). A race that drops it calls cancel() if there is one.
export type Waitable = { poll: () -> ...any, cancel: (() -> ())? }

local Types = {}

--- A rectangle {x, y, width, height}.
function Types.rect(x: number, y: number, width: number, height: number): Rect return nil :: any end
--- The old script API's rectangle convention: left, top, right, bottom.
function Types.rectFromLTRB(left: number, top: number, right: number, bottom: number): Rect return nil :: any end
--- A colour {r, g, b}, each 0-255. With one number, a grey: Types.rgb(128) is {128, 128, 128}.
function Types.rgb(r: number, g: number?, b: number?): Rgb return nil :: any end
--- A colour with alpha {r, g, b, a}, each 0-255 (a defaults to 255, opaque). With one number, every part that number, alpha included: Types.rgba(0) is transparent.
function Types.rgba(r: number, g: number?, b: number?, a: number?): Rgba return nil :: any end
--- A vector {x, y}: a 2D object's position or scale.
function Types.vec2(x: number, y: number): Vec2 return nil :: any end
--- A vector {x, y, z}; z defaults to 0.
function Types.vec3(x: number, y: number?, z: number?): Vec3 return nil :: any end
--- Texture coordinates {u, v}, as 0..1 fractions of the texture's width and height.
function Types.uv(u: number, v: number): Uv return nil :: any end
--- Rounds half to even, as the host's Math.Round does (math.floor(x + 0.5) rounds halves up).
function Types.roundEven(value: number): number return 0 end
--- Cuts the fraction off (towards zero), as a cast to an integer does.
function Types.truncate(value: number): number return 0 end
--- `value` kept within [low, high].
function Types.clamp(value: number, low: number, high: number): number return 0 end

return Types
