--!strict
-- Tweens: a value changes from where it is to a target over a number of frames, along an easing curve (@std/draw/ease).
--
--     local fade = Tween.to(title, { alpha = 0, scale = Types.vec3(2, 2, 1) }, 30, { ease = Ease.outCubic })
--     Flow.await(fade)                                  -- a task: fade:cancel(), fade:isDone(), Flow.race ...
--     Tween.play(title, { alpha = 255 }, 20)            -- the same in the running task: returns once it is done
--     Tween.value(0, 1, 60, function(v) music.volume = v end)
--     Tween.to(boss, { alpha = 128, color = Types.rgb(255, 64, 64) }, 30)   -- a stage object's looks
--
-- Over `frames` frames the value is from + (to - from) * ease(k / frames) for k = 1 .. frames, exactly `to` on the last one. The
-- first step is made when the tween starts running: at once for play, and for to and value too (a task spawned from a task runs at
-- once, up to its first wait). play returns in the frame the target is set; a task waiting for one started by to or value sees it done the frame after. 0 frames or fewer set
-- the target at once. The start is read when the tween
-- starts. A newer tween of the same property of the same object takes it over; a tween of an object ends when the object is
-- deleted; stopping a tween leaves the value where it is; a repeating tween whose task is asked to stop (requestStop) ends after the
-- round it is on. Drawn objects take any property that holds a number, a vector, a colour
-- or a rectangle; stage objects take alpha, color, scale (a number or {x, y}) and angleZ.
--
-- Errors: a property that cannot be tweened or read back, or a start and target of different kinds, raises an error when the tween
-- is made.
local Types = require("@std/core/types")
local Ease = require("@std/draw/ease")

--- What a tween takes besides the target and the frames; every field may be left out.
export type Options = {
  --- The curve: a function of t, or an Enums.LerpType. Linear if left out.
  ease: (Ease.Easing | number)?,
  --- Frames to wait before the first step.
  delay: number?,
  --- How many more times to play it (-1: for ever).
  repeats: number?,
  --- Play every other time backwards.
  yoyo: boolean?,
  --- Where to start instead of the present value: a table of properties (to, play), or nothing (value takes its start as an argument).
  from: { [string]: any }?,
  --- For value: the object the tween belongs to; it ends when the object is deleted.
  owner: { spawn: (self: any, f: () -> ()) -> Types.Task }?,
  --- For value: round numbers to whole ones (half to even).
  whole: boolean?,
}

local Tween = {}

--- Changes the properties of `target` (a drawn or stage object) to `props` over `frames` frames, as a task of its own that belongs to the object. Returns the task: wait for it with Flow.await, cancel() stops it where it is.
function Tween.to(target: any, props: { [string]: any }, frames: number, options: Options?): Types.Task return nil :: any end
--- Tween.to, run in the running task: returns once the tween is done (or the object is deleted).
function Tween.play(target: any, props: { [string]: any }, frames: number, options: Options?): () end
--- Calls `setter` with a value going from `from` to `to` over `frames` frames (numbers, or tables such as vectors and colours), as a task of its own. Returns the task.
function Tween.value<T>(from: T, to: T, frames: number, setter: (value: T) -> (), options: Options?): Types.Task return nil :: any end
--- Tween.value, run in the running task: returns once it is done.
function Tween.playValue<T>(from: T, to: T, frames: number, setter: (value: T) -> (), options: Options?): () end

return Tween
