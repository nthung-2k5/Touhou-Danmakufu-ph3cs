-- Named draw layers: where an object is drawn, by name. Each name says which space it is drawn in, whether the 2D camera moves it,
-- and where it sits among the other names of its space. Objects take a name (drawLayer); render-to-texture and hidden bands take
-- names too (@std/draw/rendertexture). There are no draw-order numbers in scripts.
--
--   Layers.define("bomb", { above = "bullets" })                  -- once, by the game (or the player script)
--   Layers.define("cutin", { below = "hud", camera = false })
--   local flash = Objects.Sprite2D.new { drawLayer = "bomb" }
--   local fade = Objects.Sprite2D.new { drawLayer = Layers.default.overlay }   -- the engine's own names, as constants
--
-- The spaces, drawn in this order:
--   background  behind the stage frame, in screen pixels: the frame picture, the side panel
--   frame       the stage frame, in its own pixels: the stage, the player, enemies, bullets, effects, the boss's HUD. 3D objects here
--               are seen through the 3D camera; `camera` says whether the script's 2D camera (@std/draw/camera Camera2D) moves the rest
--   screen      over everything, in screen pixels: menus, fades, transitions
--
-- The names that come with the engine, bottom to top, at the places the original drew those things:
--   background  backdrop, panel, panel.text
--   frame       background .. background.top (the stage background's band), player and magiccircle (together), enemies and items
--               (together), bullets,
--               effects, effects.top - all moved by the 2D camera - then hud, hud.top, which stay put
--   screen      overlay, menu, menu.highlight, transition
-- Objects on the same name are drawn in the order they were made, or by their drawOrder (@std/draw/objects).
local Layers = {}

-- The engine's three layers (danmakufu::RenderLayer) behind the spaces
local RENDER_LAYER = { background = 0, frame = 1, screen = 2 }

-- Every layer has a number in the engine. The engine's own are drawn in the order of their numbers; a defined one gets the next free
-- number and a place in the engine's list, so there is always room between two others.
local FIRST_DEFINED, LAST_DEFINED = 128, 65535
local nextId = FIRST_DEFINED
-- The end of a range that is open at the top
local OPEN_END = -1
-- The original's rule for the 2D camera: it moves the frame's priorities up to this one.
local CAMERA_LAST = 69

local named = {}
-- The numbers of the names of each space, bottom to top (the same order as in the engine; names drawn together share one)
local drawn = { background = {}, frame = {}, screen = {} }

-- The names of the draw layers that come with the engine, so that a typo is an error the editor shows:
-- drawLayer = Layers.default.overlay. Background and screen layers cover the whole window, in window pixels; frame layers are the
-- STG frame's, in its own pixels and clipped to it.
Layers.default = table.freeze({
  backdrop = "backdrop",
  panel = "panel",
  panelText = "panel.text",
  background = "background",
  backgroundTop = "background.top",
  player = "player",
  magicCircle = "magiccircle",
  enemies = "enemies",
  items = "items",
  bullets = "bullets",
  effects = "effects",
  effectsTop = "effects.top",
  hud = "hud",
  hudTop = "hud.top",
  overlay = "overlay",
  menu = "menu",
  menuHighlight = "menu.highlight",
  transition = "transition",
})

-- (called bottom to top)
local function builtin(name, space, id)
  named[name] = { space = space, id = id, camera = space == "frame" and id <= CAMERA_LAST }
  local ids = drawn[space]
  if ids[#ids] ~= id then table.insert(ids, id) end
end

builtin("backdrop", "background", 1)
builtin("panel", "background", 5)
builtin("panel.text", "background", 10)

builtin("background", "frame", 20)
builtin("background.top", "frame", 28)
builtin("player", "frame", 30)
builtin("magiccircle", "frame", 30)
builtin("enemies", "frame", 40)
builtin("items", "frame", 40)
builtin("bullets", "frame", 50)
builtin("effects", "frame", 60)
builtin("effects.top", "frame", 65)
builtin("hud", "frame", 70)
builtin("hud.top", "frame", 75)

builtin("overlay", "screen", 2)
builtin("menu", "screen", 10)
builtin("menu.highlight", "screen", 11)
builtin("transition", "screen", 100)

local function lookup(name, level)
  local entry = named[name]
  if not entry then error("no draw layer named " .. tostring(name) .. " (Layers.define makes one)", level + 1) end
  return entry
end

-- Makes the draw layer `name`, `above` or `below` an existing one (exactly one of the two), in that one's space. `camera` (frame
-- only) says whether the 2D camera moves it; by default it does what the name it is put next to does. Defining a name again the same
-- way does nothing (so every script that uses a name can define it); any other way is an error. The new layer is right next to the
-- one given: of two put above the same one, the later is the lower.
function Layers.define(name, options)
  assert(type(name) == "string", "a draw layer's name is a string")
  options = options or {}
  local above, below = options.above, options.below
  local request = ("%s|%s|%s"):format(tostring(above), tostring(below), tostring(options.camera))
  local existing = named[name]
  if existing then
    if existing.request == request then return end
    error("there is a draw layer named " .. name .. " already, placed another way", 2)
  end
  if (above == nil) == (below == nil) then error("Layers.define needs `above` or `below` (one of them)", 2) end
  local next = lookup(above or below, 2)
  local space = next.space
  if options.space ~= nil and options.space ~= space then
    error(("%s is in the %s space, not %s"):format(above or below, space, tostring(options.space)), 2)
  end
  if options.camera ~= nil and space ~= "frame" then error("only frame layers have a camera to follow", 2) end

  if nextId > LAST_DEFINED then error("too many draw layers", 2) end

  local id = nextId
  nextId += 1
  local ids = drawn[space]
  table.insert(ids, table.find(ids, next.id) + (if above then 1 else 0), id)
  local camera = space == "frame" and (if options.camera == nil then next.camera else options.camera == true)
  named[name] = { space = space, id = id, camera = camera, request = request }
  native.Dnh_Layer_Define(RENDER_LAYER[space], id, next.id, above and 1 or 0, camera and 1 or 0)
end

-- True if `name` has been made.
function Layers.has(name) return named[name] ~= nil end

-- The space of `name` ("background", "frame" or "screen") and whether the 2D camera moves it; an error if there is no such name.
function Layers.describe(name)
  local entry = lookup(name, 2)
  return entry.space, entry.camera
end

-- True if `a` is drawn under `b` (both in the same space; an error otherwise). Names drawn together (enemies, items) are neither.
function Layers.isBelow(a, b)
  local first, second = lookup(a, 2), lookup(b, 2)
  if first.space ~= second.space then error(("%s and %s are not in the same space"):format(a, b), 2) end
  local ids = drawn[first.space]
  return table.find(ids, first.id) < table.find(ids, second.id)
end

-- (internal) The engine's layer and number for `name`.
function Layers._place(name)
  local entry = lookup(name, 3)
  return RENDER_LAYER[entry.space], entry.id
end

-- (internal) The engine's layer and the numbers a range goes from and to: a name (that layer alone), or { from = name, to = name } (either may be
-- left out for the bottom or the top of the space), or { space = "frame" } for all of a space.
function Layers._range(range)
  if type(range) == "string" then
    local entry = lookup(range, 3)
    return RENDER_LAYER[entry.space], entry.id, entry.id
  end
  if type(range) ~= "table" then error("a range of draw layers is a name or { from = ..., to = ... }", 3) end
  local from = range.from and lookup(range.from, 3)
  local to = range.to and lookup(range.to, 3)
  local space = range.space or (from and from.space) or (to and to.space)
  if not RENDER_LAYER[space] then error("a range of draw layers needs a name or a space (background, frame or screen)", 3) end
  if (from and from.space ~= space) or (to and to.space ~= space) then error("a range of draw layers stays in one space", 3) end
  if from and to and table.find(drawn[space], from.id) > table.find(drawn[space], to.id) then
    error(("%s is above %s"):format(range.from, range.to), 3)
  end
  return RENDER_LAYER[space], from and from.id or 0, to and to.id or OPEN_END
end

return Layers
