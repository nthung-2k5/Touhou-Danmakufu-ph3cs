-- Tweens: a value changes from where it is to a target over a number of frames, along an easing curve (@std/draw/ease).
--
--   local Tween = require("@std/draw/tween")
--   local Ease = require("@std/draw/ease")
--   local fade = Tween.to(title, { alpha = 0, scale = Types.vec3(2, 2, 1) }, 30, { ease = Ease.outCubic })
--   Flow.await(fade)                                  -- a task: fade:cancel(), fade:isDone(), Flow.race ...
--   Tween.play(title, { alpha = 255 }, 20)            -- the same in the running task: returns once it is done
--   Tween.value(0, 1, 60, function(v) music.volume = v end)
--   Tween.to(boss, { alpha = 128, color = Types.rgb(255, 64, 64) }, 30)   -- a stage object's looks
--
-- Timing: over `frames` frames the value is from + (to - from) * ease(k / frames) for k = 1 .. frames, exactly `to` on the last one.
-- The first step is made when the tween starts running: at once for play, and for to and value too (a task spawned from a task
-- runs at once, up to its first wait). play returns in the frame the target is set; a task that waits for one started by to or value
-- sees it done the frame after, as with any task. With 0 frames or fewer the target is set at once.
--
-- Options (the last argument, all optional):
--   ease      a curve: a function of t, or an Enums.LerpType (linear by default)
--   delay     frames to wait before the first step
--   repeats   plays it this many more times (-1: for ever); yoyo plays every other time backwards
--   from      where to start instead of the present value: a table of properties for to and play
--   owner     for value: the object the tween belongs to (it ends with it); otherwise it belongs to what the running task belongs to
--
-- The start is read when the tween starts, so a tween started while another is running carries on smoothly. A newer tween of the
-- same property of the same object takes it over: the older stops changing it, and ends once it has nothing left to change. A tween
-- of an object ends when the object is deleted. Stopping a tween leaves the value where it is. A repeating tween whose task is asked to
-- stop (handle:requestStop()) finishes the round it is on and ends.
local Ease = require("@std/draw/ease")
local Types = require("@std/core/types")

local Tween = {}

-- Whole-number properties of drawn objects: their steps are rounded (half to even, as everywhere in the library)
local WHOLE = {
  alpha = true, fontSize = true, fontBorderWidth = true, maxWidth = true, maxHeight = true, complementCount = true,
  vertexCount = true,
}

-- What a stage object's looks can be tweened by: read from Stg_Object_GetLooks, written by the object's own setters
local STAGE = {
  alpha = {
    read = function(looks) return looks[1] end,
    write = function(object, value) object.alpha = value end,
    whole = true,
  },
  color = {
    read = function(looks) return Types.rgb(looks[2], looks[3], looks[4]) end,
    write = function(object, value) object:setColor(value.r, value.g, value.b) end,
  },
  scale = {
    read = function(looks) return { x = looks[5], y = looks[6] } end,
    write = function(object, value) object:setScale(value.x, value.y) end,
    shape = function(value) return if type(value) == "number" then { x = value, y = value } else value end,
  },
  angleZ = {
    read = function(looks) return looks[7] end,
    write = function(object, value) object:setAngleZ(value) end,
  },
}

-- (the object libraries are loaded only for object tweens: they need the engine, value tweens do not)
local function kindOf(target)
  if type(target) ~= "table" then return nil end
  local spawn = rawget(getmetatable(target) or {}, "spawn")
  if spawn == nil then return nil end
  if spawn == require("@std/draw/objects").DanmakufuObject.spawn then return "drawn" end
  if spawn == require("@std/game/stgobject").spawn then return "stage" end
  return nil
end

-- Who claims each (object, property) now: a newer tween replaces the claim, and the older one sees it is no longer its own
local claims = {}

local function copy(value)
  if type(value) ~= "table" then return value end
  local out = {}
  for key, part in pairs(value) do out[key] = part end
  return out
end

-- `from` blended towards `to` by t. Tables blend the parts `to` names (colours rounded and held to bytes) and keep the others.
local function blend(from, to, t, whole)
  if type(to) == "number" then
    local value = from + (to - from) * t
    return if whole then Types.roundEven(value) else value
  end
  local out = copy(from)
  local colour = to.r ~= nil or to.g ~= nil or to.b ~= nil
  for key, target in pairs(to) do
    local start = from[key]
    if start == nil then start = if key == "a" then 255 else target end
    local value = start + (target - start) * t
    out[key] = if colour then Types.clamp(Types.roundEven(value), 0, 255) else value
  end
  return out
end

-- The value at the end points: exactly the start or the target (with the parts of the start the target does not name)
local function endpoint(from, to, atEnd)
  if not atEnd then return copy(from) end
  if type(to) ~= "table" then return to end
  local out = copy(from)
  for key, value in pairs(to) do out[key] = value end
  return out
end

local function checkFrames(frames)
  if type(frames) ~= "number" then error("a tween needs a number of frames, not " .. typeof(frames), 3) end
end

local function checkOptions(options)
  if options ~= nil and type(options) ~= "table" then error("a tween's options are a table, not " .. typeof(options), 3) end
  options = options or {}
  local curve = options.ease
  if curve ~= nil and type(curve) ~= "function" and type(curve) ~= "number" then
    error("a tween's ease is a function of t or an Enums.LerpType, not " .. typeof(curve), 3)
  end
  return options
end

-- The tracks of an object tween, checked when the tween is made (the values are read when it starts)
local function describe(target, props, options)
  local kind = kindOf(target)
  if kind == nil then error("Tween.to and Tween.play take an object (a sprite, a text, an enemy ...); use Tween.value for values", 4) end
  if type(props) ~= "table" or next(props) == nil then error("a tween needs a table of the properties to change", 4) end
  local from = options.from or {}
  local tracks = {}
  for name, to in pairs(props) do
    if kind == "stage" then
      local spec = STAGE[name]
      if spec == nil then
        error(string.format("a stage object's %s cannot be tweened (alpha, color, scale and angleZ can; it moves by moveTo or move)",
          tostring(name)), 4)
      end
      if spec.shape then to = spec.shape(to) end
      tracks[#tracks + 1] = { name = name, to = to, from = from[name] and (spec.shape or copy)(from[name]), spec = spec }
    else
      if from[name] == nil and target[name] == nil then
        error(string.format("%s cannot be read back from this object: give the start as options.from.%s", tostring(name),
          tostring(name)), 4)
      end
      tracks[#tracks + 1] = { name = name, to = to, from = from[name] }
    end
  end
  return kind, tracks
end

-- Starts the tracks: reads where they start and claims them. Returns the setter of a step: set(t, raw) gives false once every
-- track was taken over.
local function begin(target, kind, tracks)
  local looks
  if kind == "stage" then
    local found, a, r, g, b, sx, sy, angle = native.Stg_Object_GetLooks(target.handle)
    looks = if found ~= 0 then { a, r, g, b, sx, sy, angle } else { 255, 255, 255, 255, 1, 1, 0 }
  end
  for _, track in ipairs(tracks) do
    if track.from == nil then
      track.from = if kind == "stage" then track.spec.read(looks) else copy(target[track.name])
    end
    track.key = kind .. ":" .. tostring(target.handle) .. ":" .. track.name
    track.token = {}
    claims[track.key] = track.token
  end

  local function set(t, raw)
    local left = 0
    for _, track in ipairs(tracks) do
      if claims[track.key] == track.token then
        left += 1
        local value
        if raw == 0 or raw == 1 then
          value = endpoint(track.from, track.to, raw == 1)
        else
          local whole = if kind == "stage" then track.spec.whole else WHOLE[track.name]
          value = blend(track.from, track.to, t, whole)
        end
        if kind == "stage" then track.spec.write(target, value) else target[track.name] = value end
      end
    end
    return left > 0
  end

  local function finish()
    for _, track in ipairs(tracks) do
      if claims[track.key] == track.token then claims[track.key] = nil end
    end
  end
  return set, finish
end

-- The frames of a tween, in the running task: start() is called at the first step and gives set(t, raw) and finish(); alive()
-- says whether to go on.
local function run(frames, options, start, alive)
  local ease = Ease.resolve(options.ease)
  local delay = options.delay or 0
  if delay > 0 then task.wait(delay) end
  if not alive() then return end
  local set, finish = start()
  local repeats = options.repeats or 0
  local played = 0
  while true do
    local backwards = options.yoyo and played % 2 == 1
    local steps = math.max(frames, 1)
    for k = 1, steps do
      if k > 1 then
        yield()
        if not alive() then return finish() end
      end
      local step = if backwards then steps - k else k -- (counted down rather than 1 - k / frames: exact steps)
      local raw = if frames <= 0 then (if backwards then 0 else 1) else step / frames
      local t = if raw == 0 or raw == 1 then raw else ease(raw)
      if not set(t, raw) then return finish() end
    end
    played += 1
    if repeats >= 0 and played > repeats then break end
    if task.current():stopRequested() then break end -- asked to stop: this round was the last
    yield()
    if not alive() then return finish() end
  end
  finish()
end

local function objectRun(target, props, frames, options)
  local kind, tracks = describe(target, props, options)
  return function()
    run(frames, options, function() return begin(target, kind, tracks) end, function() return not target.isDeleted end)
  end
end

-- Changes the properties of `target` (a drawn or stage object) to `props` over `frames` frames, as a task of its own that belongs
-- to the object. Returns the task (wait for it with Flow.await; cancel() stops it where it is).
function Tween.to(target, props, frames, options)
  checkFrames(frames)
  options = checkOptions(options)
  local body = objectRun(target, props, frames, options)
  return target:spawn(body)
end

-- Tween.to, run in the running task: returns once the tween is done (or the object is deleted).
function Tween.play(target, props, frames, options)
  checkFrames(frames)
  options = checkOptions(options)
  objectRun(target, props, frames, options)()
end

local function valueRun(from, to, frames, setter, options)
  if type(setter) ~= "function" then error("Tween.value needs a function to give the values to", 3) end
  if type(from) ~= type(to) then error("a tween's start and target are of different kinds", 3) end
  return function()
    run(frames, options, function()
      local function set(t, raw)
        if raw == 0 or raw == 1 then
          setter(endpoint(from, to, raw == 1))
        else
          setter(blend(from, to, t, options.whole))
        end
        return true
      end
      return set, function() end
    end, function() return true end)
  end
end

-- Calls `setter` with a value going from `from` to `to` over `frames` frames (numbers, or tables such as vectors and colours), as a
-- task of its own. Returns the task. options.owner (an object) makes it belong to that object; options.whole rounds numbers.
function Tween.value(from, to, frames, setter, options)
  checkFrames(frames)
  options = checkOptions(options)
  local body = valueRun(from, to, frames, setter, options)
  if options.owner ~= nil then return options.owner:spawn(body) end
  return task.spawn(body)
end

-- Tween.value, run in the running task: returns once it is done.
function Tween.playValue(from, to, frames, setter, options)
  checkFrames(frames)
  options = checkOptions(options)
  valueRun(from, to, frames, setter, options)()
end

return Tween
