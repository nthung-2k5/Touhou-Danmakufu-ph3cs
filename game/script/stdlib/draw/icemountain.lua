-- The default stage background (script/default_system/Default_Background_IceMountain.txt): three copies of a mountain range
-- scrolling towards the camera through fog, seen from a 3D camera. During a spell card the mountains disappear after a moment and
-- two scrolling textures take over. Everything lives in the frame's draw layers from "background" to "background.top"
-- (IceMountain.BAND), which is what a script applying an effect to "the background" renders into a texture.
--
-- It draws numbers from the stage's random generator, so it has to run exactly as the original did for a replay to play back the
-- same: the scrolling positions are kept as 32-bit floats (math.fround) because *when* they pass 256 decides when it draws.
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")
local Stage = require("@std/game/stage")
local BossScene = require("@std/game/bossscene").BossScene
local CameraModule = require("@std/draw/camera")

local Camera, Fog = CameraModule.Camera, CameraModule.Fog
local fround = math.fround

local IceMountain = {}

-- The draw layers a script treats as "the background" (the original's priorities 20-28), as a range for @std/draw/rendertexture
IceMountain.BAND = { from = "background", to = "background.top" }
-- The spell card pictures, over the mountains and inside the band (the original: priority 0.21)
IceMountain.SPELL_LAYER = "icemountain.spell"
Layers.define(IceMountain.SPELL_LAYER, { above = "background" })

local DIR = "script/default_system/img/"

local TILE_LENGTH = 1000

local function makeSpellSprite(file, blend)
  local sprite = Objects.Sprite2D.new {
    drawLayer = IceMountain.SPELL_LAYER,
    blendMode = blend,
    destRect = Types.rectFromLTRB(0, 0, 384, 448),
    visible = false,
  }
  sprite:setTexture(DIR .. file)
  return sprite
end

-- Run it as a task of the stage framework.
function IceMountain.run()
  -- The camera looks at the range from above and slightly behind, down its length; the fog hides where it ends
  Camera.set(Types.vec3(0, 0, 0), 550, 35, 90)
  Fog.set(0, 1000, 32, 32, 32)

  local mountains = {}
  local z = {}
  for i = 0, 2 do
    local mesh = Objects.Mesh.new { drawLayer = "background", zWrite = true, zTest = true }
    mesh:load(DIR .. "Default_Background_IceMountain.obj")
    mesh:setShader("builtin:unlit3d") -- plain textured, no lighting - just the fog
    mountains[i + 1] = mesh
    z[i + 1] = (i - 1) * TILE_LENGTH
  end

  local spellA = makeSpellSprite("Default_Background_IceMountain_Spell01.png", Enums.BlendMode.Alpha)
  local spellB = makeSpellSprite("Default_Background_IceMountain_Spell02.png", Enums.BlendMode.AddRgb)
  local u2, v2, v1 = 0, 0, 0
  local speedU2 = fround(Stage.rand(0.25, 1))
  local speedV2 = fround(Stage.rand(0.25, 1))
  local alpha = 0
  local invisibleFrames = 0

  while true do
    local scene = BossScene.current
    local spell = scene ~= nil and scene:isActive() and scene:isSpell()

    -- the mountains: scroll, and leave during a spell card
    invisibleFrames = spell and invisibleFrames + 1 or 0
    local visible = not (spell and invisibleFrames >= 60)
    for i = 1, 3 do
      mountains[i].visible = visible
      mountains[i].position = Types.vec3(0, 0, z[i])
      z[i] = z[i] + 1
      if z[i] > TILE_LENGTH then z[i] = z[i] - 3 * TILE_LENGTH end
    end

    -- the spell card's textures, fading in
    alpha = spell and alpha + 4 or 0
    local shown = math.min(alpha, 255)

    -- The first scrolls down; the second drifts about
    v1 = v1 - 1
    if v1 < 256 then v1 = v1 + 256 end

    u2 = fround(u2 + speedU2)
    if (speedU2 > 0 and u2 > 256) or (speedU2 < 0 and u2 < -256) then
      u2 = 0
      speedU2 = fround(Stage.rand(0.25, 1))
      if Stage.rand(0, 1) < 0.5 then speedU2 = -speedU2 end
    end

    v2 = fround(v2 + speedV2)
    if (speedV2 > 0 and v2 > 256) or (speedV2 < 0 and v2 < -256) then
      v2 = 0
      speedV2 = fround(Stage.rand(0.25, 1))
      if Stage.rand(0, 1) < 0.5 then speedV2 = -speedV2 end
    end

    spellA.alpha = shown
    spellA.visible = shown > 0
    spellA.sourceRect = Types.rectFromLTRB(0, v1, 255, v1 + 255)

    spellB.color = Types.rgb(shown, shown, shown)
    spellB.visible = shown > 0
    spellB.sourceRect = Types.rectFromLTRB(u2, v2, u2 + 255, v2 + 255)

    yield()
  end
end

return IceMountain
