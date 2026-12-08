--!strict
-- The default ice-mountain background of the stage framework. Scripts only need the draw layers it uses.
local Layers = require("@std/layers")

local IceMountain = {
  --- The draw layers a script treats as "the background" (the original's priorities 20-28), as a range for @std/rendertexture.
  BAND = { from = "background", to = "background.top" } :: Layers.Range,
  --- The spell card pictures, over the mountains and inside the band.
  SPELL_LAYER = "icemountain.spell",
}

return IceMountain
