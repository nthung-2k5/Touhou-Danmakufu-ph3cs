--@kind stage
--@title Preload check
--@text Test stage of preload_check: files loaded in the background say when they are done and whether they loaded

-- Run by tests/collision/RunCollisionTest.cmake (preload_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for.
local Flow = require("@std/flow")
local Sound = require("@std/sound")
local Texture = require("@std/texture")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

return {
  mainLoop = function()
    local here = script.directory()

    -- (the engine has loaded PNGs of its own by now, so the decoder is set up and even the first one goes to a worker)
    local first = Texture.loadAsync(here .. "preload_a.png")
    check("the first picture is not done in the frame it is asked for", first:isDone(), false)
    local second = Texture.loadAsync(here .. "preload_b.png")
    check("a picture on a worker is not done in the frame it is asked for", second:isDone(), false)
    check("... and both count as pending", Texture.pending(), 2)
    local again = Texture.loadAsync(here .. "preload_b.png")
    check("asked for twice, it is still one load", Texture.pending(), 2)
    check("awaiting a picture says it loaded", Flow.await(second), true)
    check("the second request ends with it", again:succeeded(), true)
    check("the first picture loaded too", Flow.await(first), true)
    local width, height = Texture.size(here .. "preload_b.png")
    check("the picture is the one asked for", tostring(width) .. "x" .. tostring(height), "16x8")
    check("a loaded picture asked for again is done at once", Texture.loadAsync(here .. "preload_b.png"):succeeded(), true)

    local missing = Texture.loadAsync(here .. "no_such_file.png")
    check("a missing picture is done at once", missing:isDone(), true)
    check("... and did not load", missing:succeeded(), false)
    check("a broken picture did not load", Flow.await(Texture.loadAsync(here .. "preload_broken.png")), false)
    check("nothing is pending after it", Texture.pending(), 0)

    local sound = Sound.preloadAsync(here .. "preload.wav")
    check("a sound is not done in the frame it is asked for", sound:isDone(), false)
    local brokenSound = Sound.preloadAsync(here .. "preload_broken.wav")
    local missingSound = Sound.preloadAsync(here .. "no_such_file.wav")
    Flow.all(sound, brokenSound, missingSound)
    check("the sound loaded", sound:succeeded(), true)
    check("a broken sound did not", brokenSound:succeeded(), false)
    check("a missing sound did not", missingSound:succeeded(), false)

    -- Used before it is ready: the engine waits for the worker instead of loading the file twice
    Sound.unload(here .. "preload.wav")
    local early = Sound.preloadAsync(here .. "preload.wav")
    check("a sound on its way can be asked for right now", Sound.preload(here .. "preload.wav"), true)
    check("... which ends its load", early:succeeded(), true)

    -- Let go of on its way, and asked for again
    Texture.unload(here .. "preload_b.png")
    local dropped = Texture.loadAsync(here .. "preload_b.png")
    Texture.unload(here .. "preload_b.png")
    check("a load let go of on its way did not succeed", dropped:succeeded(), false)
    check("asked for again, it loads", Flow.await(Texture.loadAsync(here .. "preload_b.png")), true)
    check("an outcome once seen stays", second:succeeded(), true)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
