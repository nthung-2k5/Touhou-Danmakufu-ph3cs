--@kind stage
--@title Animation check
--@text Test stage of animation_check: sprite animation files and named draw layers

-- Run by tests/collision/RunCollisionTest.cmake (animation_check in tests/CMakeLists.txt). The stage picks an animated object's clip
-- once a frame, after everything has moved: what a script sets in one frame shows from the next.
local Enemy = require("@std/enemy")
local Objects = require("@std/objects")
local Layers = require("@std/layers")
local Enums = require("@std/enums")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local function playing(enemy)
  for _, clip in ipairs({ "idle", "spin", "burst", "left", "right" }) do
    if enemy.anim:isPlaying(clip) then return clip end
  end
  return "none"
end

return {
  mainLoop = function()
    local enemy = Enemy.create(false)
    enemy.x, enemy.y = 200, 200
    check("a missing file is refused", enemy:animate(script.directory() .. "nothing.txt"), false)
    check("the file is read", enemy:animate(script.directory() .. "anim_check.txt"), true)
    yield()
    check("standing still: idle", playing(enemy), "idle")

    enemy.speed = 2
    enemy.directionAngle = 0
    yield()
    check("moving right: right", playing(enemy), "right")

    enemy.directionAngle = 180
    yield()
    check("moving left: left", playing(enemy), "left")

    enemy.directionAngle = 90
    yield()
    check("no rule holds: the clip stays", playing(enemy), "left")

    enemy.speed = 0
    enemy.anim.spinning = true
    yield()
    check("a value set by the script picks a clip", playing(enemy), "spin")
    check("a set value reads back", enemy.anim.spinning, true)

    enemy.anim.bursting = 1
    yield()
    check("an earlier rule wins", playing(enemy), "burst")
    enemy.anim.bursting = false
    enemy.anim.spinning = false
    yield()
    check("false counts as 0", playing(enemy), "idle")

    enemy:stopAnimating()
    enemy.anim.spinning = true
    yield()
    check("a stopped animation plays nothing", playing(enemy), "none")

    -- Named draw layers
    local sprite = Objects.Sprite2D.new { drawLayer = "effects" }
    check("a named layer sets the layer", sprite.layer, Enums.RenderLayer.World)
    check("and the render priority", sprite.renderPriority, 0.6)
    Layers.define("bomb", Enums.RenderLayer.Background, 0.25)
    sprite.drawLayer = "bomb"
    check("a defined layer", sprite.layer, Enums.RenderLayer.Background)
    check("at its priority", sprite.renderPriority, 0.25)
    check("its name reads back", sprite.drawLayer, "bomb")
    check("an unknown layer is an error", (pcall(function() sprite.drawLayer = "nowhere" end)), false)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
