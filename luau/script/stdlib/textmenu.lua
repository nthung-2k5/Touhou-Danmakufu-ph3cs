-- The menus of the engine's own screens: a vertical text menu, and the arrow keys as a cursor.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Player = require("@std/player")

local TextMenu = {}
TextMenu.__index = TextMenu

local KeyState = Enums.KeyState
local VirtualKey = Enums.VirtualKey

-- A line of text in the look of the engine's menus: blue letters with a white border, on the stage layer.
function TextMenu.makeText(content, x, y, size, borderWidth)
  return Objects.Text.new {
    content = content,
    fontSize = size,
    fontBold = true,
    fontColorTop = Types.rgb(128, 128, 255),
    fontColorBottom = Types.rgb(64, 64, 255),
    fontBorderType = Enums.TextBorderType.Full,
    fontBorderColor = Types.rgb(255, 255, 255),
    fontBorderWidth = borderWidth or 2,
    layer = Enums.RenderLayer.Stage,
    renderPriority = 0.1,
    position = Types.vec3(x, y, 0),
  }
end

-- A vertical menu: up and down (with hold-repeat) move, OK picks; the selected entry glows.
function TextMenu.new(labels, x, y, pitch)
  pitch = pitch or 32
  local self = setmetatable({ items = {}, glows = {}, selected = 0, hold = 0, armed = false }, TextMenu)

  for i, label in ipairs(labels) do
    self.items[i] = TextMenu.makeText(label, x, y + (i - 1) * pitch, 20)

    local glow = TextMenu.makeText(label, x, y + (i - 1) * pitch, 20)
    glow.blendMode = Enums.BlendMode.AddRgb
    glow.renderPriority = 0.11 -- above its label, which it is added onto
    glow.visible = false
    self.glows[i] = glow
  end
  return self
end

-- One frame of input: the number (from 1) of the chosen entry, or nil while still choosing.
function TextMenu:update()
  -- The key that opened the menu has to be let go of first
  local ok = Player.getKeyState(VirtualKey.Ok)
  if not self.armed then
    self.armed = ok == KeyState.Free
    return nil
  end

  if ok == KeyState.Push then return self.selected + 1 end

  local up = Player.getKeyState(VirtualKey.Up)
  local down = Player.getKeyState(VirtualKey.Down)
  if up == KeyState.Push then
    self.selected = self.selected - 1
  elseif down == KeyState.Push then
    self.selected = self.selected + 1
  elseif up == KeyState.Hold or down == KeyState.Hold then
    self.hold = self.hold + 1
    if self.hold == 30 or (self.hold > 30 and self.hold % 10 == 0) then
      self.selected = self.selected + (up == KeyState.Hold and -1 or 1)
    end
  else
    self.hold = 0
  end

  local count = #self.items
  self.selected = (self.selected % count + count) % count

  for i, glow in ipairs(self.glows) do glow.visible = i - 1 == self.selected end
  return nil
end

function TextMenu:delete()
  for _, item in ipairs(self.items) do item:delete() end
  for _, glow in ipairs(self.glows) do glow:delete() end
end

-- The arrow keys as a menu cursor: one step on the press, then (after a delay) a step every few frames while held. A single counter
-- serves all four directions, as in the original menus.
local DirectionPad = {}
DirectionPad.__index = DirectionPad

local DIRECTIONS = {
  { VirtualKey.Up, 0, -1 }, { VirtualKey.Down, 0, 1 }, { VirtualKey.Left, -1, 0 }, { VirtualKey.Right, 1, 0 },
}

function DirectionPad.new(delay, interval)
  return setmetatable({ delay = delay or 20, interval = interval or 10, hold = 0 }, DirectionPad)
end

-- The step to take this frame as dx, dy: 0, 0 for none.
function DirectionPad:update()
  for _, direction in ipairs(DIRECTIONS) do
    local state = Player.getKeyState(direction[1])
    if state == KeyState.Push or state == KeyState.Hold then
      self.hold = self.hold + 1
      local fire = state == KeyState.Push or self.hold == self.delay
        or (self.hold > self.delay and self.hold % self.interval == 0)
      if fire then return direction[2], direction[3] end
      return 0, 0
    end
  end

  self.hold = 0
  return 0, 0
end

return { TextMenu = TextMenu, DirectionPad = DirectionPad }
