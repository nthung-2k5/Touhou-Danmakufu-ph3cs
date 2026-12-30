--@kind stage
--@title Tween check
--@text Test stage of tween_check: tweens of drawn objects and of the looks of stage objects, in the engine

-- Run by tests/runners/RunStageTest.cmake (tween_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and the
-- summary line the test looks for. The frame-by-frame timing is tests/native/StdlibTweenTest.cpp's; this checks what only the engine
-- can show: the objects' own properties, the stage objects' looks as the engine keeps them, ownership and what is drawn.
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")
local RenderTexture = require("@std/draw/rendertexture")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Flow = require("@std/core/flow")
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")
local Enemy = require("@std/game/enemy")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local DS = require("@std/bullets/ds")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local TARGET = "tween_check"
local EFFECT = "script/default_system/img/Default_Effect.png"

local function picture(layer)
  RenderTexture.render(TARGET, layer, true)
  yield() -- (carried out at the end of the frame)
  yield()
  return Texture.encode(TARGET, nil, Enums.ImageFormat.Bmp)
end

local function looks(object)
  local found, a, r, g, b, sx, sy, angle = native.Stg_Object_GetLooks(object.handle)
  if found == 0 then return "none" end
  return string.format("%d %d %d %d %g %g %g", a, r, g, b, sx, sy, angle)
end

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    Layers.define("tweens", { above = "overlay" })
    local blank = picture("tweens")

    -- A sprite: several properties at once, as a task of its own that ends on the right frame
    local sprite = Objects.Sprite2D.new { drawLayer = "tweens", position = Types.vec3(200, 150, 0) }
    sprite:setTexture(EFFECT)
    local shown = picture("tweens")
    check("the sprite is seen", shown ~= blank, true)
    local fade = Tween.to(sprite, { alpha = 0, color = Types.rgb(255, 0, 0), scale = Types.vec2(2, 2) }, 10)
    task.wait(5) -- the tween has made 5 steps (the first at once, when it was made)
    check("half way: alpha", sprite.alpha, 128) -- 255 * (1 - 5/10) = 127.5, rounded half to even
    check("half way: colour", string.format("%d %d %d", sprite.color.r, sprite.color.g, sprite.color.b), "255 128 128")
    check("half way: scale", sprite.scale.x, 1.5)
    Flow.await(fade)
    check("the end: alpha", sprite.alpha, 0)
    check("the end: colour", string.format("%d %d %d", sprite.color.r, sprite.color.g, sprite.color.b), "255 0 0")
    check("the end: scale", string.format("%g %g", sprite.scale.x, sprite.scale.y), "2 2")
    check("a sprite tweened to alpha 0 is not seen", picture("tweens"), blank)

    -- play, with a curve, and back
    Tween.play(sprite, { alpha = 255, scale = Types.vec2(1, 1), color = Types.rgb(255, 255, 255) }, 6, { ease = Ease.outCubic })
    check("played back: alpha", sprite.alpha, 255)
    check("played back: seen as before", picture("tweens"), shown)

    -- The newer tween of a property takes it over; the older ends once it has nothing left to change
    local slow = Tween.to(sprite, { alpha = 0 }, 30)
    task.wait(4)
    local fast = Tween.to(sprite, { alpha = 200 }, 3)
    Flow.await(fast)
    task.wait(3)
    check("the newer tween decides", sprite.alpha, 200)
    check("the older one ended", slow:isDone(), true)

    -- A text's colours and angle
    local label = Objects.Text.new { content = "tween", drawLayer = "tweens" }
    Tween.play(label, { fontColorTop = Types.rgb(0, 128, 255), angleZ = 90 }, 4)
    check("text colour", string.format("%d %d %d", label.fontColorTop.r, label.fontColorTop.g, label.fontColorTop.b), "0 128 255")
    check("text angle", label.angleZ, 90)
    label:delete()

    -- A tween of an object ends when it is deleted, leaving the rest alone
    local doomed = Tween.to(sprite, { alpha = 0 }, 30)
    task.wait(3)
    sprite:delete()
    task.wait(2)
    check("deleting the object ends its tween", doomed:isDone(), true)

    -- Stage objects: their looks, read back from the engine
    local enemy = Enemy.create(false)
    enemy.life = 100
    enemy.x, enemy.y = 192, 100
    enemy.alpha = 255
    check("an enemy's looks at first", looks(enemy), "255 255 255 255 1 1 0")
    Tween.play(enemy, { alpha = 100, color = Types.rgb(10, 20, 30), scale = 2, angleZ = 90 }, 6)
    check("an enemy's looks after", looks(enemy), "100 10 20 30 2 2 90")
    Tween.play(enemy, { scale = { x = 1, y = 3 } }, 2)
    check("scale x and y apart", looks(enemy), "100 10 20 30 1 3 90")

    local shot = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, motion = Motion.linear { speed = 0, angle = 90 } })
    local shotFade = Tween.to(shot, { alpha = 64 }, 4)
    Flow.await(shotFade)
    check("a shot's alpha", string.sub(looks(shot), 1, 3), "64 ")
    local gone = Tween.to(shot, { alpha = 0 }, 20)
    task.wait(2)
    shot:delete()
    task.wait(2)
    check("deleting a shot ends its tween", gone:isDone(), true)

    local ok, err = pcall(Tween.to, enemy, { position = Types.vec3(0, 0, 0) }, 10)
    check("a stage object's position is not tweened", not ok and string.find(err, "cannot be tweened", 1, true) ~= nil, true)
    enemy:delete()

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
