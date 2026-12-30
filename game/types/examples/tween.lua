--!strict
local Objects = require("@std/draw/objects")
local Enemy = require("@std/game/enemy")
local Types = require("@std/core/types")
local Flow = require("@std/core/flow")
local Tween = require("@std/draw/tween")
local Ease = require("@std/draw/ease")
local Enums = require("@std/core/enums")
local Signal = require("@std/core/signal")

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

    -- a helper that ends with the task that started it, and a connection that does too
    local helper = task.spawnFor(task.current(), function() while true do yield() end end)
    local hit = Signal.new()
    hit:connect(function() end, task.current())
    task.setOwner(nil)
    print(helper:isDone())

    -- asking a task to stop: it decides when
    local attack = task.spawn(function()
      local self = task.current()
      while not self:stopRequested() do
        Flow.race(30, self:whenStopRequested())
      end
    end)
    attack:requestStop()
  end,
}
