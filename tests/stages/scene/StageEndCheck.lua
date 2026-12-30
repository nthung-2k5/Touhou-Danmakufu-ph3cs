--@kind stage
--@title Stage end check
--@text Test stage of stage_end_check: what a package keeps when a stage it started ends

-- Run by tests/runners/RunStageTest.cmake (stage_end_check in tests/CMakeLists.txt). A stage cannot start another one, so this
-- makes the call that ends a package's stage (Stg_ResetStage, in both runners) itself. Prints one PASS or FAIL line per check and the
-- summary line the test looks for.
local Flow = require("@std/core/flow")
local Sound = require("@std/engine/sound")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local LOADED, NONE = 2, 0 -- (PreloadState; an AssetLoad would remember that it was done)

return {
  mainLoop = function()
    local here = script.directory()
    local background, atOnce = here .. "preload.wav", here .. "preload_at_once.wav"

    check("the sound loaded in the background", Flow.await(Sound.preloadAsync(background)), true)
    check("the sound loaded at once", Sound.preload(atOnce), true)
    local object = Sound.create(background)
    object.loop = true
    object:play()
    check("a sound object plays", object.isPlaying, true)

    for round = 1, 2 do
      local after = " after stage " .. round
      native.Stg_ResetStage()
      check("the background load is kept" .. after, native.Dnh_Sound_PreloadState(background), LOADED)
      -- (a file still in memory is ready in the frame it is asked for; one that has to be read again is not)
      check("the file loaded at once is kept" .. after, Sound.preloadAsync(atOnce):isDone(), true)
      Sound.unload(atOnce)
      Sound.preload(atOnce)
      check("sound objects are gone" .. after, object.isPlaying, false)
    end

    Sound.unload(background)
    check("a kept file can still be let go of", native.Dnh_Sound_PreloadState(background), NONE)
    check("... and is read again when asked for", Sound.preloadAsync(background):isDone(), false)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
