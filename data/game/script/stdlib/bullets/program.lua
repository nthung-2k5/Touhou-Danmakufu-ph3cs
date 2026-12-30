-- Bullet programs (docs/scripting/bullet-programs.md): small programs in their own language that run natively on
-- every bullet they drive, each frame, with no script call per bullet. Load one, then fire bullets with it:
--
--   local Wave = Program.load("program/wave.bullet")
--   Shot.fire(x, y, { style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 24 }, program = Wave, uniforms = { amplitude = 40 } })
--
-- `uniforms` sets the program's batch uniforms by name for the bullets of that fire. A group (Program.group()) steers the group
-- uniforms of every bullet fired into it, at any time:
--
--   local g = Program.group()
--   Shot.fire(x, y, { style = DS.BALL_S_RED, program = Wave, group = g })
--   g:set("phase", 90)
--
-- Programs name shot styles by the DS names (style BALL_S_RED); Program.defineStyle adds others.
local DS = require("@std/bullets/ds")
local Style = require("@std/bullets/style")

local Program = {}
Program.__index = Program

local Group = {}
Group.__index = Group

-- The DS names, defined once, before the first program is compiled
local stylesDefined = false
local function defineStyles()
  if stylesDefined then return end
  stylesDefined = true
  for name, id in pairs(DS) do native.Stg_Program_DefineStyle(name, id) end
end

-- The errors of the last load that failed, as text
local function lastErrors()
  local bytes = native.Stg_Program_CopyLastErrors(native.Stg_Program_LastErrorsLength())
  local parts = {}
  for i = 1, #bytes, 4096 do parts[#parts + 1] = string.char(table.unpack(bytes, i, math.min(i + 4095, #bytes))) end
  return table.concat(parts)
end

local function wrap(id, what)
  if id < 0 then error(("bullet program %s does not compile:\n%s"):format(what, lastErrors()), 3) end
  return setmetatable({ id = id, name = what }, Program)
end

-- A program file (resolved beside the script's game folder), loaded once; loading it again gives the same program.
function Program.load(path)
  if type(path) ~= "string" then error("Program.load takes the path of a program file", 2) end
  defineStyles()
  return wrap(native.Stg_Program_Load(path), path)
end

-- A program from its text.
function Program.source(text)
  if type(text) ~= "string" then error("Program.source takes the text of a program", 2) end
  defineStyles()
  return wrap(native.Stg_Program_Source(text), "<inline>")
end

function Program.isProgram(value) return getmetatable(value) == Program end

-- The built-in program the Motion presets compile to: every bullet fired without a program runs it. It has no hooks (the engine's
-- movement does it all) and, unlike other programs, keeps the motion's :after changes.
function Program.motionPreset() return wrap(native.Stg_Program_MotionPreset(), "<motion>") end

-- A style name programs may use, for a shot-data id (a Style works too).
function Program.defineStyle(name, style)
  defineStyles()
  local graphic = Style.resolve(style)
  native.Stg_Program_DefineStyle(name, graphic)
end

-- How many programmed bullets are alive, and how many emits were dropped (the emit limit or the shot cap) this stage.
function Program.bulletCount() return native.Stg_Program_BulletCount() end
function Program.droppedEmits() return native.Stg_Program_DroppedEmits() end

-- The numbers of a uniform value: a number, a boolean, a Style, or a table of 2 or 3 numbers (vec2, vec3)
local function lanes(value, name, level)
  local t = type(value)
  if t == "number" then return { value } end
  if t == "boolean" then return { if value then 1 else 0 } end
  if t == "vector" then return { value.x, value.y, value.z } end
  if getmetatable(value) == Style then return { value.graphic } end
  if t == "table" and type(value[1]) == "number" then
    local out = {}
    for i = 1, math.min(#value, 3) do out[i] = value[i] end
    return out
  end
  error(("uniform %s: a number, a boolean, a Style or { x, y [, z] }, not %s"):format(name, typeof(value)), level + 1)
end

-- (internal) The program section of a bullet description: program, group, length, then (index, lanes, values...) per uniform
function Program:_encode(out, group, uniforms, level)
  level = (level or 1) + 1
  local section = {}
  if uniforms ~= nil then
    if type(uniforms) ~= "table" then error("uniforms is a table of names to values", level) end
    for name, value in pairs(uniforms) do
      local index = native.Stg_Program_UniformIndex(self.id, name)
      if index < 0 then error(("%s has no uniform %s"):format(self.name, tostring(name)), level) end
      if native.Stg_Program_UniformIsGroup(self.id, index) ~= 0 then
        error(("%s is a group uniform of %s: set it on a group"):format(name, self.name), level)
      end
      local values = lanes(value, name, level)
      local count = native.Stg_Program_UniformLanes(self.id, index)
      table.insert(section, index)
      table.insert(section, count)
      for i = 1, count do table.insert(section, values[i] or 0) end
    end
  end
  local groupId = 0
  if group ~= nil then
    if getmetatable(group) ~= Group then error("group must be a Program.group()", level) end
    groupId = group.id
  end
  table.insert(out, self.id)
  table.insert(out, groupId)
  table.insert(out, #section)
  for _, v in section do table.insert(out, v) end
end

-- Drives a shot that already exists with this program from now on: a laser program a straight or loose laser (made with
-- Shot.createStraightLaser / Shot.createLooseLaser), a motion program any other shot but a curvy laser. `options` may give its
-- `uniforms` and `group` as for Shot.fire. The program starts over on it (AGE 0, spawn() next frame).
--
--   local beam = Shot.createStraightLaser(x, y, 90, 0, 16, 0, DS.BEAM_RED, 0)
--   Sweep:drive(beam, { uniforms = { span = 60 } })
function Program:drive(shot, options)
  if type(shot) ~= "table" or type(shot.handle) ~= "number" then error("drive takes a Shot", 2) end
  options = options or {}
  local section = {}
  self:_encode(section, options.group, options.uniforms, 2)
  if native.Stg_Program_Bind(shot.handle, section) == 0 then
    error(("%s cannot drive that shot (the reason is in the log)"):format(self.name), 2)
  end
end

-- A new group for this stage.
function Program.group() return setmetatable({ id = native.Stg_ProgramGroup_Create() }, Group) end

-- Sets a group uniform (by name) of every program its bullets run, from their next hook on.
function Group:set(name, value)
  native.Stg_ProgramGroup_Set(self.id, name, lanes(value, name, 2))
end

-- The value last set: a number, or a table of 2 or 3 numbers; nil if never set.
function Group:get(name)
  local values = native.Stg_ProgramGroup_Get(self.id, name, 3)
  if #values == 0 then return nil end
  if #values == 1 then return values[1] end
  return values
end

-- How many of its bullets are alive.
function Group:count() return native.Stg_ProgramGroup_Count(self.id) end

-- Deletes its bullets (with the delete effect unless `immediate`); returns how many.
function Group:deleteBullets(immediate) return native.Stg_ProgramGroup_DeleteBullets(self.id, if immediate then 0 else 1) end

Program.Group = Group
return Program
