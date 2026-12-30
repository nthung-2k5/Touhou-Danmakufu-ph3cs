--!strict
-- Common data and the replay user data, as a script uses them (checked against the typed stubs by the luau_types test).
local CommonData = require("@std/engine/commondata")
local Replay = require("@std/engine/replayfiles")

return {
  initialize = function()
    CommonData.set("difficulty", 3)
    local score = CommonData.area("score")
    score:set("stage1", { 1200, 800 })
    local first = score:get("stage1", { 0 })
    print(CommonData.get("difficulty", 1), first, score:has("stage2"), #score:keys(), #CommonData.areaNames())

    local lives = CommonData.ref("lives", 3)
    if lives:isValid() then lives:set(2) end
    print(lives:get(0))

    local ok, why = score:save()
    if not ok then print("save failed", why) end
    CommonData.saveName = "ExRumia"
    print(CommonData.savePath("score"), score:load("data/score.dat"))

    CommonData.copyArea("backup", "score")
    CommonData.deleteArea("backup")
    local bytes = score:encode()
    print(score:decode(bytes), CommonData.exists("score"))
    print(score:saveToReplay(), score:loadFromReplay())

    local file = Replay.newFile("Rumia")
    file:setUserData("difficulty", 3)
    print(file:hasUserData("difficulty"), file:getUserData("difficulty", 1))
  end,
}
