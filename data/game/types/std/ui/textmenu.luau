--!strict
-- The menus of the engine's own screens: a vertical text menu, and the arrow keys as a cursor.
--
--     local menu = TextMenu.new({ "Start", "Replay", "Quit" }, 260, 240)
--     local chosen: number?
--     repeat
--       yield()
--       chosen = menu:update()
--     until chosen
--     menu:delete()
local Objects = require("@std/draw/objects")

--- A vertical menu: up and down (with hold-repeat) move, OK picks; the selected entry glows.
export type TextMenu = {
  items: { Objects.Text },
  glows: { Objects.Text },
  --- The selected entry, from 0.
  selected: number,
  --- One frame of input: the number (from 1) of the chosen entry, or nil while still choosing.
  update: (self: TextMenu) -> number?,
  delete: (self: TextMenu) -> (),
}

--- The arrow keys as a menu cursor: one step on the press, then (after a delay) a step every few frames while held.
export type DirectionPad = {
  delay: number,
  interval: number,
  --- The step to take this frame as dx, dy: 0, 0 for none.
  update: (self: DirectionPad) -> (number, number),
}

local TextMenu = {}
--- A line of text in the look of the engine's menus: blue letters with a white border, on the stage layer.
function TextMenu.makeText(content: string, x: number, y: number, size: number, borderWidth: number?): Objects.Text return nil :: any end
--- A menu with one entry per label, the first at (x, y), `pitch` pixels (default 32) apart.
function TextMenu.new(labels: { string }, x: number, y: number, pitch: number?): TextMenu return nil :: any end

local DirectionPad = {}
--- A pad that repeats after `delay` frames held (20 by default), then every `interval` frames (10 by default).
function DirectionPad.new(delay: number?, interval: number?): DirectionPad return nil :: any end

return { TextMenu = TextMenu, DirectionPad = DirectionPad }
