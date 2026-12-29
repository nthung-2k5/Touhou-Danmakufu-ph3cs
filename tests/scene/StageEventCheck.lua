--@kind stage
--@title Stage event check
--@text Test stage of stage_event_check: the listeners of the stage's events are given objects, not handles

-- Run by tests/collision/RunCollisionTest.cmake (stage_event_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for.
local Player = require("@std/player")
local Events = require("@std/events")
local Shot = require("@std/shot")
local Enemy = require("@std/enemy")
local Item = require("@std/item")
local Collider = require("@std/collider")
local DS = require("@std/ds")
local Motion = require("@std/motion")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

return {
  mainLoop = function()
    for _ = 1, 20 do yield() end
    local player = Player.current()

    -- An item, by hand: collecting and cancelling
    local item = Item.create(Item.Type.Point, 100, 100, 10)
    local collected, cancelled
    Events.itemCollect:connect(function(got) if got == item then collected = got end end)
    Events.itemCancel:connect(function(got) if got == item then cancelled = got end end)
    item.movingToPlayer = true
    yield()
    item.movingToPlayer = false
    yield()
    yield()
    check("itemCollect gives the item", collected, item)
    check("itemCancel gives the item", cancelled, item)
    check("an Item, with its members", collected ~= nil and collected.isDeleted, false)
    check("not another item", item == Item.create(Item.Type.Point, 50, 50, 10), false)

    -- A shot of the player hits an enemy, and one hits nothing
    local enemy = Enemy.create()
    enemy.x, enemy.y, enemy.life = 60, 60, 1000
    enemy:collider{ hurtbox = Collider.circle(30) }
    local hits = {}
    Events.playerShotDeleted:connect(function(shot, _, hit) hits[shot.handle] = { shot = shot, hit = hit } end)
    local hitting = Shot.createPlayerShot(60, 60, 0, 270, 1, 1, 1)
    local missing = Shot.createPlayerShot(300, 100, 0, 270, 1, 1, 1)
    for _ = 1, 5 do yield() end
    missing.penetration = 0
    for _ = 1, 60 do yield() end
    local hit, miss = hits[hitting.handle], hits[missing.handle]
    check("playerShotDeleted gives the shot", hit and hit.shot, hitting)
    check("and the enemy it hit", hit and hit.hit, enemy)
    check("which is an Enemy, with its members", hit ~= nil and hit.hit ~= nil and hit.hit.life < 1000, true)
    check("the shot that hit nothing is told of", miss ~= nil, true)
    check("nil when it hit nothing", miss and miss.hit, nil)
    enemy:delete()

    -- An enemy shot on the player: a graze, then a hit
    local grazed, by
    Events.graze:connect(function(shot) grazed = shot end)
    Events.playerHit:connect(function(other) by = other end)
    player:setInvincibilityFrame(0)
    local bullet = Shot.fireOne(player.x, player.y, { style = DS.BALL_M_RED, motion = Motion.linear{ speed = 0, angle = 0 } })
    for _ = 1, 20 do
      if by then break end
      bullet.x, bullet.y = player.x, player.y
      yield()
    end
    check("playerHit gives the shot", by, bullet)
    check("a Shot, with its members", by ~= nil and type(by.isDeleted), "boolean")
    if grazed then check("graze gives a shot, with its members", type(grazed.isDeleted), "boolean") end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
