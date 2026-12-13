--!strict
-- Plain value helpers: rectangles, colours and 3D vectors are tables with named fields.
export type Rect = { x: number, y: number, width: number, height: number }
export type Rgb = { r: number, g: number, b: number }
export type Vec3 = { x: number, y: number, z: number }

--- A running task (task.spawn, obj:spawn return one); the same as the engine's Task.
export type Task = { cancel: (self: Task) -> (), isDone: (self: Task) -> boolean }

--- Something Flow.await can wait for that is not a number, a task, a signal or a function: done once poll() returns true (the values
--- after it are what the wait returns). A race that drops it calls cancel() if there is one.
export type Waitable = { poll: () -> ...any, cancel: (() -> ())? }

local Types = {}

--- A rectangle {x, y, width, height}.
function Types.rect(x: number, y: number, width: number, height: number): Rect return nil :: any end
--- The old script API's rectangle convention: left, top, right, bottom.
function Types.rectFromLTRB(left: number, top: number, right: number, bottom: number): Rect return nil :: any end
--- A colour {r, g, b}, each 0-255.
function Types.rgb(r: number, g: number, b: number): Rgb return nil :: any end
--- A vector {x, y, z}; z defaults to 0.
function Types.vec3(x: number, y: number?, z: number?): Vec3 return nil :: any end
--- Rounds half to even, as the host's Math.Round does (math.floor(x + 0.5) rounds halves up).
function Types.roundEven(value: number): number return 0 end
--- Cuts the fraction off (towards zero), as a cast to an integer does.
function Types.truncate(value: number): number return 0 end
--- `value` kept within [low, high].
function Types.clamp(value: number, low: number, high: number): number return 0 end

return Types
