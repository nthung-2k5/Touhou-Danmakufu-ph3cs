--@kind package
--@title EXルーミアパッケージ
--@text EXルーミアトパッケージ
--@stage false

-- ExRumia_Package_Main: a title screen (Start / Replay / Quit) that plays two ExRumia stages in a row, then offers to save a replay, go
-- back to the title or try again. A package script isn't a stage itself - it starts one with Stages.start whenever it needs one; the
-- keys of each stage it plays are recorded so the run can be saved, and the Replay entry plays a saved one back. The pause key holds the
-- stage and offers to carry on, end it or start again (not while a replay plays: a replay cannot be held), and each scene fades in over
-- the picture of the one before.
--
-- The package is the root of one tree of scenes: the title and end screens are scenes it plays for their answer, each stage is a
-- stage run it waits for (its Enums.StageResult), and the stage plays the boss fight as a scene of its own (ExRumiaStage.lua).
local Actions = require("@std/engine/actions")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Objects = require("@std/draw/objects")
local Stages = require("@std/game/stages")
local Replay = require("@std/engine/replayfiles")
local ReplayScenes = require("@std/ui/replayscenes")
local Pause = require("@std/ui/pause")
local Transition = require("@std/ui/transition")
local TextMenu = require("@std/ui/textmenu").TextMenu
local Scene = require("@std/core/scene")
local Hud = require("@std/ui/hud")

local STAGE_COUNT = 2
local PLAYER_NAME = "Rumia"
local STORE = "ExRumia_Package_Main"

local TITLE_START, TITLE_REPLAY, TITLE_QUIT = 1, 2, 3
local END_SAVE_REPLAY, END_TITLE, END_RETRY = 1, 2, 3

local StageResult = Enums.StageResult

-- The picture behind the screens
local function background()
  local image = Objects.Sprite2D.new { drawLayer = "backdrop" }
  image:setTexture(script.directory() .. "Title.png")
  image.sourceRect = Types.rect(0, 0, 640, 480)
  image.destRect = Types.rect(0, 0, 640, 480)
  return image
end

-- Waits for a menu to be answered: the number of the entry (from 1).
local function choose(menu)
  local choice = menu:update()
  while not choice do
    yield()
    choice = menu:update()
  end
  return choice
end

-- TTitleScene
local function titleScene()
  local image = background()
  local title = TextMenu.makeText("パッケージサンプル", 48, 48, 40)

  local menu = TextMenu.new({ "Start", "Replay", "Quit" }, 48, 360)
  local choice = choose(menu)

  menu:delete()
  title:delete()
  image:delete()
  return choice
end

-- TEndScene: the verdict and what to do next
local function endScene(cleared)
  local image = background()
  local verdict = TextMenu.makeText(cleared and "Stage Clear!" or "Game Over", 48, 120, 40)

  local menu = TextMenu.new({ "リプレイを保存", "タイトルへ", "最初からやり直す" }, 48, 320)
  local choice = choose(menu)

  menu:delete()
  verdict:delete()
  image:delete()
  return choice
end

-- TStageScene: the stages one after the other; any failure ends the run. With a replay they are played back from it.
-- Returns whether every stage was cleared, the replays of the stages that were recorded, and how the player left it early (nil, or
-- "end" / "retry" from the pause screen).
local function playStages(playback)
  local cleared = false
  local recorded = {}
  local leftBy = nil

  local marker = playback and TextMenu.makeText("REPLAY", 432, 14, 16) or nil

  local lastRun = nil
  for stageNumber = 1, STAGE_COUNT do
    -- (the original used the same stage script for both - "for the time being")
    local stageReplay
    if playback then
      stageReplay = playback:stage(stageNumber)
    else
      stageReplay = Replay.newStage()
    end
    if stageReplay == nil then break end -- the replayed run ended before this stage

    local run = Stages.start(script.directory() .. "ExRumiaStage.lua", {
      replay = stageReplay,
      holdWhenOver = true,
      transition = { fade = 16 },
      carry = lastRun and lastRun:endState() or nil, -- score, lives, bombs and power go on from the stage before
    })
    lastRun = run
    while not run:isFinished() do
      if playback then
        -- Cancel stops a replay
        if Actions.pressed("cancel") then run:terminate() end
      elseif Actions.pressed("pause") then
        run:setPaused(true)
        local choice = Pause.run()
        if choice ~= "resume" then
          leftBy = choice
          run:terminate()
        else
          run:setPaused(false)
        end
      end
      yield()
    end

    if playback then
      stageReplay:release()
    else
      recorded[#recorded + 1] = stageReplay
    end
    if leftBy or run:result() ~= StageResult.Cleared then break end

    cleared = stageNumber == STAGE_COUNT
  end

  if lastRun and lastRun:isHeld() then
    Transition.hold()
    lastRun:close()
    Transition.release(16)
  end

  if marker then marker:delete() end
  return cleared, recorded, leftBy
end

-- What the run just played, ready to be saved
local function makeReplay(recorded)
  local file = Replay.newFile(PLAYER_NAME)
  for _, stageReplay in ipairs(recorded) do file:addStage(stageReplay) end
  return file
end

local function releaseAll(recorded)
  for _, stageReplay in ipairs(recorded) do stageReplay:release() end
end

return {
  hud = Hud.Default.new(), -- one HUD for the whole run: it stays on screen from the first stage to the second

  mainLoop = function()
    while true do
      local title = Scene.play(titleScene)
      if title == TITLE_QUIT then
        script.close() -- ClosePackage()
        return
      end

      if title == TITLE_REPLAY then
        local selected = ReplayScenes.select(STORE, script.directory() .. "Title.png")
        if selected then
          playStages(selected)
          selected:release()
        end
      else
        local choice
        repeat
          local cleared, recorded, leftBy = playStages(nil)
          if leftBy then
            -- stopped from the pause screen: back to the title, or straight into another try
            choice = leftBy == "retry" and END_RETRY or END_TITLE
          else
            choice = Scene.play(endScene, cleared)
          end

          if choice == END_SAVE_REPLAY then
            local file = makeReplay(recorded)
            ReplayScenes.save(STORE, script.directory() .. "Title.png", file)
            file:release()
          end
          releaseAll(recorded)
        until choice ~= END_RETRY
      end
    end
  end,
}
