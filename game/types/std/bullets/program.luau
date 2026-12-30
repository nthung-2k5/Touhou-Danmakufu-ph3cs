--!strict
-- Bullet programs: small programs in their own language that run natively on every bullet they drive. Load one, then fire bullets
-- with it (Shot.fire's program, uniforms and group).
--   local Wave = Program.load("program/wave.bullet")
--   Shot.fire(x, y, { style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 24 }, program = Wave, uniforms = { amplitude = 40 } })
--
-- Errors: load and source raise an error if the program does not compile (the message holds the errors); fire and drive do for a
-- uniform the program does not have.
local Style = require("@std/bullets/style")

export type DriveOptions = {
  --- The program's batch uniforms by name, as for Shot.fire
  uniforms: { [string]: number | boolean | Style.Style | { number } }?,
  --- The group whose group uniforms steer it
  group: Group?,
}

export type Program = {
  id: number,
  name: string,
  --- Drives a shot that already exists with this program from now on: a laser program a straight or loose laser
  --- (Shot.createStraightLaser / Shot.createLooseLaser), a motion program any other shot but a curvy laser. The program starts
  --- over on it (AGE 0, spawn() next frame). Errors if the program cannot drive that shot.
  drive: (self: Program, shot: { handle: number }, options: DriveOptions?) -> (),
}

export type Group = {
  id: number,
  --- Sets a group uniform (by name) of every program its bullets run, from their next hook on.
  set: (self: Group, name: string, value: number | boolean | Style.Style | { number }) -> (),
  --- The value last set: a number, or a table of 2 or 3 numbers; nil if never set.
  get: (self: Group, name: string) -> (number | { number })?,
  --- How many of its bullets are alive.
  count: (self: Group) -> number,
  --- Deletes its bullets (with the delete effect unless `immediate`); returns how many.
  deleteBullets: (self: Group, immediate: boolean?) -> number,
}

local Program = {}
--- A program file, loaded once; loading it again gives the same program. Errors (with the compile errors in the log) if it does
--- not compile.
function Program.load(path: string): Program return nil :: any end
--- A program from its text.
function Program.source(text: string): Program return nil :: any end
--- Whether `value` is a program (made by load or source).
function Program.isProgram(value: any): boolean return false end
--- The built-in program the Motion presets compile to (every bullet fired without a program runs it): no hooks, and the motion's
--- :after changes are kept.
function Program.motionPreset(): Program return nil :: any end
--- A style name programs may use (the DS names are defined already).
function Program.defineStyle(name: string, style: Style.Style | number) end
--- How many programmed bullets are alive.
function Program.bulletCount(): number return 0 end
--- How many emits the emit limit or the shot cap dropped this stage.
function Program.droppedEmits(): number return 0 end
--- A new group for this stage.
function Program.group(): Group return nil :: any end
return Program
