--@kind stage
--@title Preload check
--@text Test stage of preload_check: files loaded in the background say when they are done and whether they loaded

-- Run by tests/runners/RunStageTest.cmake (preload_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for.
local Enums = require("@std/core/enums")
local Flow = require("@std/core/flow")
local Sound = require("@std/engine/sound")
local Texture = require("@std/draw/texture")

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

    -- A picture too large to be sent to the GPU in one frame (512 x 3072, in parts of 1024 rows): red and green say the row, blue the
    -- column. Once by itself, and once needed while it is on its way.
    local tall = here .. "preload_tall.png"
    local function pixel(x, y)
      local bmp = Texture.encode(tall, { left = x, top = y, right = x + 1, bottom = y + 1 }, Enums.ImageFormat.Bmp)
      local b, g, r = string.byte(bmp, string.unpack("<I4", bmp, 11) + 1, -1)
      return string.format("%d,%d,%d", r, g, b)
    end
    for _, wait in { true, false } do
      local how = if wait then "in the background" else "at once"
      local load = Texture.loadAsync(tall)
      if wait then check("a large picture loads", Flow.await(load), true) end
      local width, height = Texture.size(tall)
      check("a large picture has its size, " .. how, string.format("%dx%d", width, height), "512x3072")
      for _, y in { 0, 1023, 1024, 2047, 2048, 3071 } do
        check(string.format("row %d, %s", y, how), pixel(511, y), string.format("%d,%d,255", y // 16, y % 16 * 16))
      end
      check("the first column, " .. how, pixel(0, 1500), "93,192,0")
      Texture.unload(tall)
      yield()
      yield()
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
