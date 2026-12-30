--@kind stage
--@title Shape check
--@text Test stage of collision_shapes: rectangles and capsules through the real engine

-- Run by tests/runners/RunStageTest.cmake. Prints one PASS or FAIL line per behaviour and, at the end, a summary the
-- test looks for: a script error or a stage that never gets there fails it too.
local Enemy = require("@std/game/enemy")
local Collider = require("@std/game/collider")
local Enums = require("@std/core/enums")
local Item = require("@std/game/item")
local Player = require("@std/game/player")
local Shot = require("@std/bullets/shot")
local SpellArea = require("@std/game/spellarea")
local Stage = require("@std/game/stage")
local DS = require("@std/bullets/ds")
local Motion = require("@std/bullets/motion")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local function still(x, y, angle, graphic)
  local shot = Shot.fireOne(x, y, { style = graphic or DS.BALL_S_RED, delay = 0, motion = Motion.linear{ speed = 0, angle = angle } })
  shot.autoDelete = false
  return shot
end

return {
  mainLoop = function()
    check("shot sheet loads", Shot.loadEnemyShotData(script.directory() .. "KnifeShotData.toml"), true)
    -- sheets whose picture is in the folder above theirs
    check("shot sheet finds ../ picture", Shot.loadEnemyShotData(script.directory() .. "sheets/ParentShotData.toml"), true)
    check("item sheet finds ./../ picture", Item.loadData(script.directory() .. "sheets/ParentItemData.toml"), true)
    local player = Player.current()
    player.forbidSpell = true
    player.eraseShotsOnHit = false -- a test bullet that hits is used again
    player.forbidShot = true -- the replay holds fire: only the shots made here may hit
    player:setInvincibilityFrame(100000)

    -- a probe is a tiny shot moved about: does `object` reach (x, y)?
    local probe = still(0, 0, 0)
    local function reaches(object, x, y)
      probe.x, probe.y = x, y
      probe:setHitCircle(0.25)
      return object:intersects(probe)
    end

    -- ---- shot sheet shapes, on knives flying down (their top is toward +y, their right toward -x) ----
    local capsule, square, both, slant, plain =
      still(40, 40, 90, 900), still(100, 40, 90, 901), still(160, 40, 90, 902), still(220, 40, 90, 903), still(280, 40, 90, 904)
    local sideways = still(40, 130, 0, 900) -- the same capsule on a knife flying right
    local scaled = still(340, 40, 90, 900)
    scaled:setHitScale(2, 2)
    for _ = 1, 3 do yield() end

    check("capsule reaches toward the tip", reaches(capsule, 40, 60.5), true)
    check("capsule ends round just past it", reaches(capsule, 40, 62), false)
    check("capsule is 3 wide", reaches(capsule, 42.8, 49), true)
    check("capsule is not wider", reaches(capsule, 43.8, 49), false)
    check("capsule shot has no default circle", reaches(capsule, 46, 40), false)
    check("square sits where the graphic's right is", reaches(square, 100 - 13, 40), true)
    check("square is not on the other side", reaches(square, 100 + 13, 40), false)
    check("square shot has no default circle", reaches(square, 100, 40), false)
    check("circle and bar: the circle", reaches(both, 160, 43), true)
    check("circle and bar: the bar behind", reaches(both, 169, 24), true)
    check("circle and bar: nothing in front", reaches(both, 169, 56), false)
    check("slanted rect: along its slant", reaches(slant, 220 - 10 - 6, 40 + 10 + 6), true)
    check("slanted rect: not across it", reaches(slant, 220 - 10 + 6, 40 + 10 + 6), false)
    check("no entry still gets the default circle", reaches(plain, 287, 40), true)
    check("default circle is its usual size", reaches(plain, 289, 40), false)
    check("a turned knife turns its capsule", reaches(sideways, 60.5, 130), true)
    check("a turned knife leaves the old place", reaches(sideways, 40, 150.5), false)
    check("hit scale stretches a capsule", reaches(scaled, 340, 40 + 41), true)
    check("hit scale widens it", reaches(scaled, 345.5, 58), true)

    -- ---- a script's own shapes on a shot: stage offsets that do not turn ----
    local own = still(100, 200, 200)
    own:setHitRect(40, 10, 0, 20, 90)
    for _ = 1, 2 do yield() end
    own:setHitRect(40, 10, 0, 20, 90)
    check("own rect runs along its angle", reaches(own, 100, 239), true)
    check("own rect is 10 across", reaches(own, 106, 220), false)
    check("own rect replaces the graphic's circle", reaches(own, 100, 197), false)
    own:addHitCapsule(4, -30, 0, -20, 0)
    check("an added capsule hits", reaches(own, 70, 203.5), true)
    check("and the rect is still there", reaches(own, 100, 239), true)
    own:setHitCircle(3)
    check("setting a circle replaces boxes", reaches(own, 100, 239), false)
    check("setting a circle replaces capsules", reaches(own, 75, 200), false)

    local laser = Shot.createStraightLaser(200, 200, 0, 150, 20, 0, DS.BALL_S_BLUE, 0)
    laser.autoDelete = false
    for _ = 1, 15 do yield() end
    check("a straight laser hits along its line", reaches(laser, 275, 200), true)
    laser:setHitCapsule(5, 0, 40, 30, 40)
    check("with its own capsule the line is off", reaches(laser, 275, 200), false)
    check("and the capsule hits", reaches(laser, 234, 240), true)

    -- loose and curved lasers: a script's own hit areas replace their path, as offsets from their head (as on a straight laser)
    local loose = Shot.createLooseLaser(20, 420, 4, 0, 60, 12, DS.BALL_S_BLUE, 0)
    local curve = Shot.createCurveLaser(20, 380, 3, 0, 20, 12, DS.BALL_S_BLUE, 0)
    loose.autoDelete, curve.autoDelete = false, false
    for _ = 1, 25 do yield() end
    check("a loose laser hits along its path", reaches(loose, loose.x - 30, loose.y), true)
    check("a curved laser hits along its path", reaches(curve, curve.x - 20, curve.y), true)
    loose:setHitCircle(5, 0, -30)
    loose:addHitRect(10, 10, 0, 30)
    curve:setHitCapsule(5, -10, -30, 10, -30)
    check("a loose laser takes a script's circle", reaches(loose, loose.x + 4, loose.y - 30), true)
    check("and its rect", reaches(loose, loose.x + 4.5, loose.y + 34.5), true)
    check("the circle is only 5 wide", reaches(loose, loose.x + 6, loose.y - 30), false)
    check("and the loose laser's path is off", reaches(loose, loose.x - 30, loose.y), false)
    check("a curved laser takes a script's capsule", reaches(curve, curve.x + 9, curve.y - 30), true)
    check("the capsule ends round", reaches(curve, curve.x + 15.5, curve.y - 30), false)
    check("and the curved laser's path is off", reaches(curve, curve.x - 20, curve.y), false)
    for _ = 1, 3 do yield() end
    check("the areas follow the loose laser's head", reaches(loose, loose.x, loose.y - 30), true)
    check("and the curved laser's", reaches(curve, curve.x, curve.y - 30), true)
    loose:delete(); curve:delete()

    -- ---- enemies: hit areas that follow them ----
    local follower = Enemy.create(false)
    follower.x, follower.y, follower.life = 200, 300, 100
    follower:collider { both = { Collider.capsule(-20, 0, 20, 0, 3), Collider.rect(6, 20, 0, 30) } }
    for _ = 1, 3 do yield() end
    check("enemy capsule", reaches(follower, 222, 300), true)
    check("enemy rect", reaches(follower, 200, 339), true)
    follower.x = 300
    for _ = 1, 3 do yield() end
    check("enemy capsule follows", reaches(follower, 322, 300), true)
    check("enemy rect follows", reaches(follower, 300, 339), true)
    check("nothing left behind", reaches(follower, 222, 300), false)
    follower:delete()

    -- ---- enemy hurtboxes take damage, and homing finds them ----
    local struck, missed = Enemy.create(false), Enemy.create(false)
    struck.x, struck.y, struck.life = 100, 100, 100
    missed.x, missed.y, missed.life = 250, 100, 100
    struck:collider { hurtbox = Collider.rect(40, 10) }
    missed:collider { hurtbox = Collider.capsule(-20, 0, 20, 0, 6) }
    local function playerShot(x, y)
      local shot = Shot.createPlayerShot(x, y, 0, 0, 5, 1000000, 1)
      shot.autoDelete = false
      shot:setHitCircle(1)
      return shot
    end
    local on, off = playerShot(121, 100), playerShot(271, 115)
    -- (the player's own bullets, with their wide hit circles, may be flying about too: only the two shots made here count)
    local function hitBy(enemy, shot)
      for _, hitter in ipairs(enemy:intersectedShots(Enums.ShotOwner.Player)) do
        if hitter.handle == shot.handle then return true end
      end
      return false
    end
    local onHits, offHits = false, false
    local lifeBefore = struck.life
    for _ = 1, 6 do
      on:setHitCircle(1.5)
      off:setHitCircle(1.5)
      yield()
      onHits = onHits or hitBy(struck, on)
      offHits = offHits or hitBy(missed, off)
    end
    check("a player shot over a rect hits it", onHits, true)
    check("and costs the enemy life", struck.life <= lifeBefore - 5, true)
    check("a player shot past the end of a capsule does not hit it", offHits, false)
    -- the same shot, moved just within reach of the capsule's round end
    off.x, off.y = 276, 104
    for _ = 1, 3 do
      off:setHitCircle(1.5)
      yield()
      offHits = offHits or hitBy(missed, off)
    end
    check("and does once within reach of its round end", offHits, true)
    yield()
    local ex, ey = Stage.nearestEnemyPosition(90, 100)
    check("homing finds a rect by its centre", string.format("%s,%s", tostring(ex), tostring(ey)), "100,100")
    on:delete(); off:delete(); struck:delete(); missed:delete()

    -- ---- a bomb made of a rect and a capsule erases what it covers ----
    local spell = SpellArea.create()
    spell.damage = 0
    spell.eraseShot = true
    local inside, beside = still(318, 303, 90), still(318, 322, 90)
    local underBeam, pastBeam = still(343, 351, 90), still(352, 350, 90)
    for _, shot in ipairs({ inside, beside, underBeam, pastBeam }) do shot.spellResist = false end
    for _ = 1, 4 do
      spell:setRect(300, 300, 40, 10)
      spell:setCapsule(300, 350, 340, 350, 3)
      yield()
    end
    check("a bomb rect erases inside it", inside.isDeleted, true)
    check("and spares what is outside", beside.isDeleted, false)
    check("a bomb capsule erases under its round end", underBeam.isDeleted, true)
    check("and spares what is past it", pastBeam.isDeleted, false)
    spell:delete()

    -- ---- the player: graze from a rect beside it, then hits from each kind of shape ----
    -- Whether `place`, called for a few frames while the player is up and can be hurt, gets the player hit
    local function hitsPlayer(place)
      for _ = 1, 300 do
        if player.state == Enums.PlayerState.Normal then break end
        yield()
      end
      player.life = 9
      for _ = 1, 3 do
        player:setInvincibilityFrame(0)
        place()
        yield()
        if player.state ~= Enums.PlayerState.Normal then return true end
      end
      return false
    end

    local near = still(0, 0, 90)
    local grazeBefore = Stage.getGraze()
    check("a rect beside the player does not hit", hitsPlayer(function()
      near.x, near.y = player.x, player.y
      near:setHitRect(2, 40, 12, 0)
    end), false)
    check("but grazes", Stage.getGraze() > grazeBefore, true)

    -- an added rect hits although the first one is well out of reach
    check("a rect added to a shot hits the player", hitsPlayer(function()
      near.x, near.y = player.x, player.y
      near:setHitRect(2, 2, 80, 0)
      near:addHitRect(20, 20, 0, 0)
    end), true)
    near.x, near.y = -50, -50
    near:setHitCircle(0.5)

    check("a capsule over the player hits", hitsPlayer(function()
      near.x, near.y = player.x, player.y
      near:setHitCapsule(9, -15, 0, 15, 0)
    end), true)
    near:delete()

    local body = Enemy.create(false)
    body.x, body.y, body.life = -50, -50, 100
    check("an enemy rect over the player hurts on contact", hitsPlayer(function()
      body.x, body.y = player.x, player.y
      body:collider { body = Collider.rect(24, 24, 0, 0, 30) }
    end), true)
    body.x, body.y = -50, -50 -- an attached shape stays: take it off the player while it recovers
    check("an enemy capsule over the player hurts on contact", hitsPlayer(function()
      body.x, body.y = player.x, player.y
      body:collider { body = Collider.capsule(-10, 0, 10, 0, 6) }
    end), true)
    body:delete()

    -- ---- what touched the player and a bomb is what touched them last frame, not everything since the stage began ----
    local function lists(touched, shot)
      for _, other in ipairs(touched) do
        if other.handle == shot.handle then return true end
      end
      return false
    end

    for _ = 1, 300 do
      if player.state == Enums.PlayerState.Normal then break end
      yield()
    end
    player:setInvincibilityFrame(100000)
    local toucher = still(0, 0, 90)
    for _ = 1, 2 do
      toucher.x, toucher.y = player.x, player.y
      toucher:setHitCircle(4)
      yield()
    end
    check("the player lists the shot touching it", lists(player:intersectedShots(Enums.ShotOwner.Enemy), toucher), true)
    for _ = 1, 2 do
      toucher.x, toucher.y = -50, -50 -- gone from the player, but still there
      toucher:setHitCircle(4)
      yield()
    end
    check("and drops it once it has moved away", lists(player:intersectedShots(Enums.ShotOwner.Enemy), toucher), false)
    toucher:delete()

    local area = SpellArea.create()
    area.damage = 0
    area.eraseShot = true -- (a bomb that does not erase is never tested against enemy shots)
    local covered = still(205, 305, 90)
    covered.spellResist = true -- so it outlives the bomb
    for _ = 1, 2 do
      area:setRect(200, 300, 20, 20)
      yield()
    end
    check("a bomb lists the shot under it", lists(area:intersectedShots(Enums.ShotOwner.Enemy), covered), true)
    covered.x, covered.y = -50, -50
    for _ = 1, 2 do
      area:setRect(200, 300, 20, 20)
      yield()
    end
    check("and drops it once the shot has left", lists(area:intersectedShots(Enums.ShotOwner.Enemy), covered), false)
    area:delete()
    covered:delete()

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
