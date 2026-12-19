--!strict
local Objects = require("@std/objects")
local Enemy = require("@std/enemy")
local Types = require("@std/types")
local Flow = require("@std/flow")
local Tween = require("@std/tween")
local Ease = require("@std/ease")
local Enums = require("@std/enums")

return {
  mainLoop = function()
    local title = Objects.Sprite2D.new { position = Types.vec3(192, 120, 0) }
    local fade = Tween.to(title, { alpha = 0, scale = Types.vec3(2, 2, 1) }, 30, { ease = Ease.outCubic, delay = 10 })
    Flow.await(fade)
    Tween.play(title, { alpha = 255 }, 20, { ease = Enums.LerpType.Smooth })
    local pulse = Tween.to(title, { scale = Types.vec3(1.1, 1.1, 1) }, 15, { repeats = -1, yoyo = true })
    pulse:cancel()

    local boss = Enemy.create(true)
    Tween.play(boss, { alpha = 128, color = Types.rgb(255, 64, 64), scale = 1.5, angleZ = 90 }, 30)

    local volume = 0
    Tween.playValue(0, 1, 60, function(v: number) volume = v end, { ease = Ease.inOutSine })
    local spin = Tween.value(0, 360, 60, function(v: number) title.angleZ = v end, { owner = title, ease = function(t) return t * t end })
    print(volume, spin:isDone(), Ease.fromLerp(Enums.LerpType.SineOut)(0.5))
  end,
}
