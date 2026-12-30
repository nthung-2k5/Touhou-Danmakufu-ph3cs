--!strict
-- Sound objects, items, textures and trajectories, as a script uses them (checked against the typed stubs by the luau_types test).
local Sound = require("@std/engine/sound")
local Item = require("@std/game/item")
local Texture = require("@std/draw/texture")
local Flow = require("@std/core/flow")
local Objects = require("@std/draw/objects")
local Enums = require("@std/core/enums")
local Stage = require("@std/game/stage")
local Types = require("@std/core/types")

return {
  mainLoop = function()
    local boss = Texture.loadAsync("script/demo/boss.png")
    local theme = Sound.preloadAsync("script/demo/theme.ogg")
    if not Flow.await(boss) then print("no picture: " .. boss.path) end
    local model = Objects.Mesh.preloadAsync("script/demo/stage.glb")
    Flow.all(boss, theme, model)
    if not model:succeeded() then Objects.Mesh.unload(model.path) end
    print(theme:isDone(), theme:succeeded(), Texture.pending())

    local music = Sound.create("script/demo/theme.ogg", Sound.Division.Bgm)
    if music then
      music.volume = 0.5
      music.loop = true
      music:setLoopTime(12.5, 0)
      music:play()
      music:fade(-0.25)
      print(music.length, music.isPlaying, music.format == Sound.Format.Ogg)
      music:stop(500)
      music:delete()
    end
    Sound.setDivisionVolume(Sound.Division.Se, 0.8)

    if Item.loadData("script/demo/items.toml") then
      local drop = Item.createUser(1, 192, 100, 500, 192, 300)
      if drop then drop:moveToPlayer() end
    end
    local power = Item.create(Enums.ItemType.Power, 100, 100, 10)
    if power then
      power.renderScore = false
      power:setScale(1.5)
    end
    Item.createScoreText(1000, 100, 80)

    local trail = Objects.Trajectory3D.new { alpha = 200 }
    trail:setTexture("script/demo/trail.png")
    trail:setInitialLine(Types.vec3(0, 0, 0), Types.vec3(0, 10, 0))
    trail.alphaVariation = 1
    trail.complementCount = 4
    print(Stage.currentFps())
    Texture.unload("script/demo/boss.png")
    yield()
  end,
}
