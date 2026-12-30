--!strict
-- A package's own HUD, as a script writes it (checked against the typed stubs by the luau_types test).
local Hud = require("@std/ui/hud")
local Objects = require("@std/draw/objects")
local Stages = require("@std/game/stages")
local Transition = require("@std/ui/transition")
local Types = require("@std/core/types")

local MyHud = Hud.define(Hud.Default)

function MyHud:createPanel()
  self.text = Objects.Text.new { drawLayer = "panel.text", position = Types.vec3(428, 48, 0) }
end

function MyHud:updatePanel(state: Hud.HudState)
  local boss = state.boss
  self.text.content = "Score " .. state.score .. (if boss and boss:isActive() then " (boss)" else "")
end

local plain: Hud.DefaultHud = Hud.Default.new()
plain.visible = false

return {
  hud = MyHud.new(),
  mainLoop = function()
    local first = Stages.start("script/mypackage/Stage1.lua", { holdWhenOver = true })
    while not first:isFinished() do yield() end
    Transition.hold("frame")
    Stages.start("script/mypackage/Stage2.lua", { carry = first:endState(), transition = { fade = 16, area = "frame" } })
  end,
}
