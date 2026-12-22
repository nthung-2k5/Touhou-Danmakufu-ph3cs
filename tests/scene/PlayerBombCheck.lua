--@kind stage
--@title Player bomb check
--@text Test stage of player_bomb_check: a script can call the player's bomb (Player:callBomb), as the bomb key does

-- Run by tests/collision/RunCollisionTest.cmake (player_bomb_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for. All checks run within one frame, so the replay's own keys cannot bomb in between.
local Player = require("@std/player")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

return {
  initialize = function() end,
  mainLoop = function()
    for _ = 1, 20 do yield() end
    local player = Player.current()
    check("there is a player", player ~= nil, true)

    -- No bomb in stock: nothing happens
    player.spell = 0
    check("no bomb left: not called", player:callBomb(), false)
    check("no bomb left: stock stays", player.spell, 0)
    check("no bomb left: no spell", player.isSpellActive, false)

    -- Bombing forbidden: not called, stock kept
    player.spell = 3
    player.forbidSpell = true
    check("forbidden: not called", player:callBomb(), false)
    check("forbidden: stock kept", player.spell, 3)
    check("forbidden: no spell", player.isSpellActive, false)

    -- Allowed: one bomb used and the spell starts
    player.forbidSpell = false
    check("allowed: called", player:callBomb(), true)
    check("allowed: one bomb used", player.spell, 2)
    check("allowed: the spell is active", player.isSpellActive, true)

    -- A spell is going on: a second call does nothing
    check("active: not called again", player:callBomb(), false)
    check("active: stock kept", player.spell, 2)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
