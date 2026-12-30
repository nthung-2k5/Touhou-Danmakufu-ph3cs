--@kind single
--@title HelloSprite
--@text Orbiting sprites: the scripting proof of concept.
--@stage false

-- The smallest script that shows something: its main loop orbits a sprite, and partway through it starts a second task that orbits a
-- second sprite the other way. A task started mid-run first runs on the NEXT frame, like in the original Danmakufu.
local Types = require("@std/core/types")
local Objects = require("@std/draw/objects")

local CENTER_X, CENTER_Y = 240, 240

local function orbitPosition(angleDegrees, radius)
  local radians = math.rad(angleDegrees)
  return Types.vec3(CENTER_X + math.cos(radians) * radius, CENTER_Y + math.sin(radians) * radius, 0)
end

local function newSprite()
  local sprite = Objects.Sprite2D.new {
    sourceRect = Types.rect(0, 0, 64, 64),
    destRect = Types.rect(-32, -32, 64, 64),
  }
  sprite:setTexture(script.directory() .. "HelloSprite.png")
  return sprite
end

-- A standalone task: orbits `sprite` around the screen centre forever at the given radius and speed.
local function orbit(sprite, radius, degreesPerFrame)
  local angle = 0
  while true do
    angle = (angle + degreesPerFrame) % 360
    sprite.position = orbitPosition(angle, radius)
    sprite.angleZ = angle
    yield()
  end
end

return {
  mainLoop = function()
    local sprite = newSprite()

    local frame = 0
    local angle = 0
    local radius = 64

    while true do
      -- 90 frames in, a second sprite orbits as a task of its own (it starts moving on frame 91)
      if frame == 90 then task.spawn(orbit, newSprite(), 96, -2) end

      angle = (angle + 1) % 360
      sprite.position = orbitPosition(angle, radius)
      sprite.angleZ = angle

      frame = frame + 1
      yield()
    end
  end,
}
