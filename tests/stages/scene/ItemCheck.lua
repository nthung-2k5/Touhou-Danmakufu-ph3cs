--@kind stage
--@title Item check
--@text Test stage of item_check: how the built-in items move, look, are picked up and scored, and the bonus items of cleared shots

-- Run by tests/runners/RunStageTest.cmake (item_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and the
-- summary line the test looks for. It pins what the engine does today, so that a change to the item code shows here.
local DS = require("@std/bullets/ds")
local Enemy = require("@std/game/enemy")
local Enums = require("@std/core/enums")
local Events = require("@std/game/events")
local Item = require("@std/game/item")
local Motion = require("@std/bullets/motion")
local Player = require("@std/game/player")
local RenderTexture = require("@std/draw/rendertexture")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")
local Texture = require("@std/draw/texture")

local Type, MoveType = Enums.ItemType, Enums.ItemMoveType

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s, want %s)", if got == want then "PASS" else "FAIL", name, tostring(got), tostring(want)))
end

local function frames(count)
  for _ = 1, count do yield() end
end

local function clear()
  for _, item in Item.all() do item:delete() end
  yield()
end

-- The items on the stage of one type (a score number has its type for an image id)
local function countOf(kind)
  local count = 0
  for _, item in Item.all() do
    if item.imageId == kind then count += 1 end
  end
  return count
end

-- An item that stays where it is made, whatever the player does
local function still(kind, x, y)
  local item = Item.create(kind, x, y, 0)
  item.moveType = MoveType.None
  item.autoCollect = Enums.ItemAutoCollect.None
  return item
end

local BUILT_IN = {
  { name = "OneUp", hue = "red+blue", kind = Type.OneUp, scores = false },
  { name = "OneUpSmall", hue = "red+blue", kind = Type.OneUpSmall, scores = false },
  { name = "Spell", hue = "green", kind = Type.Spell, scores = false },
  { name = "SpellSmall", hue = "green", kind = Type.SpellSmall, scores = false },
  { name = "Power", hue = "red", kind = Type.Power, scores = true },
  { name = "PowerSmall", hue = "red", kind = Type.PowerSmall, scores = true },
  { name = "Point", hue = "blue", kind = Type.Point, scores = true },
  { name = "PointSmall", hue = "blue", kind = Type.PointSmall, scores = true },
}

-- What the listeners heard since the last take()
local heard = {}
local function take()
  local all = heard
  heard = {}
  return table.concat(all, " ")
end

local TARGET = "item_check"

-- What the target holds of the box of 40 x 40 pixels around (x, y) of the playfield: the drawn part's width and height, its top
-- edge in the playfield, and the sums of its red, green and blue
local function seenAt(x, y)
  local frame = Stage.frame()
  local left, top = frame.x + x - 20, frame.y + math.max(y - 20, 0)
  local rect = { left = left, top = top, right = left + 40, bottom = top + 40 }
  local data = buffer.fromstring(Texture.encode(TARGET, rect, Enums.ImageFormat.Bmp))
  local start, width, signedHeight = buffer.readu32(data, 10), buffer.readi32(data, 18), buffer.readi32(data, 22)
  local height, size = math.abs(signedHeight), buffer.readu16(data, 28) // 8
  local stride = (width * size + 3) // 4 * 4
  local x0, x1, y0, y1 = math.huge, -1, math.huge, -1
  local red, green, blue = 0, 0, 0
  for row = 0, height - 1 do
    local py = if signedHeight > 0 then height - 1 - row else row -- (a positive height: the bottom row comes first)
    for px = 0, width - 1 do
      local at = start + row * stride + px * size
      local b, g, r = buffer.readu8(data, at), buffer.readu8(data, at + 1), buffer.readu8(data, at + 2)
      if r + g + b > 60 then
        x0, x1, y0, y1 = math.min(x0, px), math.max(x1, px), math.min(y0, py), math.max(y1, py)
        red, green, blue = red + r, green + g, blue + b
      end
    end
  end
  return { width = x1 - x0 + 1, height = y1 - y0 + 1, top = y0 + top - frame.y, red = red, green = green, blue = blue }
end

-- The same of what the items' layer shows now
local function look(x, y)
  RenderTexture.render(TARGET, "items", true)
  frames(2)
  return seenAt(x, y)
end

local function hue(seen)
  local most = math.max(seen.red, seen.green, seen.blue)
  if most <= 0 then return "nothing" end
  local parts = {}
  for _, name in { "red", "green", "blue" } do
    if seen[name] > most * 0.75 then table.insert(parts, name) end
  end
  return table.concat(parts, "+")
end

local function checkMovement(player)
  -- A new item flies 128 pixels up, a sixteenth of the way left each frame, for 60 frames; then it falls, faster and faster up to 2.5
  local item = Item.create(Type.Power, 100, 300, 10)
  item.autoCollect = Enums.ItemAutoCollect.None
  check("a new built-in item flies to a point", item.moveType, MoveType.ToPosition)
  local y, speed, worst = 300, 0, 0
  for frame = 0, 149 do
    if frame < 60 then y -= (y - 172) / 16
    elseif frame > 60 then
      speed = math.min(speed + 0.05, 2.5)
      y += speed
    end
    yield()
    worst = math.max(worst, math.abs(item.y - y), math.abs(item.x - 100))
  end
  check("it rises, then falls", worst < 0.01, true)
  check("it is falling now", item.moveType, MoveType.Down)

  -- On its way to the player: 6 pixels a frame, and 0.075 more each frame
  local before = item.y
  item:moveToPlayer()
  yield()
  local first = math.sqrt((item.x - 100) ^ 2 + (item.y - before) ^ 2)
  check("it sets off to the player at 6", math.abs(first - 6) < 0.01, true)
  local x1, y1 = item.x, item.y
  yield()
  local second = math.sqrt((item.x - x1) ^ 2 + (item.y - y1) ^ 2)
  check("then gets faster by 0.075", math.abs(second - 6.075) < 0.01, true)
  check("and closer", math.abs(item.x - player.x) < math.abs(100 - player.x), true)
  clear()
end

local function checkPickup(player)
  for i, spec in BUILT_IN do
    take()
    local score = Stage.getScore()
    local item = Item.create(spec.kind, player.x, player.y, 100 + i)
    yield()
    check(spec.name .. ": picked up", item.isDeleted, true)
    check(spec.name .. ": the score it adds", Stage.getScore() - score, if spec.scores then 100 + i else 0)
    check(spec.name .. ": events", take(), "get:" .. spec.kind)
    check(spec.name .. ": score numbers", countOf(Type.ScoreText), if spec.scores then 1 else 0)
    clear()
  end

  local score = Stage.getScore()
  local item = Item.create(Type.Point, player.x, player.y, 70)
  item.renderScore = false
  yield()
  check("without a score number: the score", Stage.getScore() - score, 70)
  check("without a score number: none", countOf(Type.ScoreText), 0)
  clear()

  take()
  score = Stage.getScore()
  local custom = Item.createUser(1, player.x, player.y, 80)
  yield()
  check("custom item: picked up", custom.isDeleted, true)
  check("custom item: the score", Stage.getScore() - score, 80)
  check("custom item: events", take(), "get:" .. Type.User)
  check("custom item: score numbers", countOf(Type.ScoreText), 1)
  clear()

  -- How near is near enough: the player's 24 pixels, or the item's own radius if that is larger
  local near, far = still(Type.Point, player.x - 23, player.y), still(Type.Point, player.x - 25, player.y)
  local wide = still(Type.Point, player.x - 39, player.y)
  wide.hitRadius = 40
  local off = still(Type.Point, player.x, player.y)
  off.intersectionEnable = false
  yield()
  check("23 pixels away: picked up", near.isDeleted, true)
  check("25 pixels away: not", far.isDeleted, false)
  check("39 pixels away with a radius of 40: picked up", wide.isDeleted, true)
  check("intersection off: not", off.isDeleted, false)
  score = Stage.getScore()
  off:collect()
  check("collect() takes it all the same", off.isDeleted, true)
  clear()
end

local function checkScoreText()
  local score = Stage.getScore()
  local text = Item.createScoreText(1234, 100, 200)
  yield()
  check("a score number rises by 1", text.y, 199)
  frames(9)
  check("and goes on", text.y, 190)
  Item.collectAll()
  yield()
  check("it is not collected", text.movingToPlayer, false)
  local lived = 11
  while not text.isDeleted and lived < 100 do
    yield()
    lived += 1
  end
  check("it goes after 32 frames", lived, 32)
  check("and is worth nothing", Stage.getScore() - score, 0)
end

local function checkCollecting()
  local kinds = Enums.ItemCollectType
  local function collected(start)
    local item = still(Type.Point, 60, 60)
    item.autoCollect = Enums.ItemAutoCollect.All
    take()
    start(item)
    frames(2)
    local events, moving = take(), item.movingToPlayer
    Item.cancelCollect()
    frames(2)
    local after = take()
    check("cancelled", after .. " " .. tostring(item.movingToPlayer), "cancel:" .. Type.Point .. ":" .. Enums.ItemCancelType.CancelAll .. " false")
    clear()
    return events .. " " .. tostring(moving)
  end
  check("collectAll", collected(function() Item.collectAll() end), "collect:" .. Type.Point .. ":" .. kinds.CollectAll .. " true")
  check("collectInCircle", collected(function() Item.collectInCircle(60, 60, 20) end), "collect:" .. Type.Point .. ":" .. kinds.InCircle .. " true")
  check("collectInCircle elsewhere", (function()
    local item = still(Type.Point, 60, 60)
    item.autoCollect = Enums.ItemAutoCollect.All
    Item.collectInCircle(200, 60, 20)
    frames(2)
    local moving = item.movingToPlayer
    clear()
    return moving
  end)(), false)
end

local function checkDeleteClip()
  -- 64 pixels outside the left, right and bottom edges; an item above the playfield always stays
  local width, height = Stage.frameWidth(), Stage.frameHeight()
  local inside = { left = still(Type.Point, -63, 100), right = still(Type.Point, width + 63, 100), bottom = still(Type.Point, 60, height + 63) }
  local outside = { left = still(Type.Point, -65, 100), right = still(Type.Point, width + 65, 100), bottom = still(Type.Point, 60, height + 65) }
  local above = still(Type.Point, 60, -5000)
  local kept = still(Type.Point, -65, 200)
  kept.autoDelete = false
  yield()
  for _, side in { "left", "right", "bottom" } do
    check("63 pixels out on the " .. side .. ": kept", inside[side].isDeleted, false)
    check("65 pixels out on the " .. side .. ": deleted", outside[side].isDeleted, true)
  end
  check("far above: kept", above.isDeleted, false)
  check("autoDelete off: kept", kept.isDeleted, false)
  clear()

  -- Edges of a script's own; those of the enemies are not the items'
  Item.setDeleteClip(10, 20, 30, 40)
  Enemy.setDeleteClip(100, 100, 100, 100)
  inside = { left = still(Type.Point, -9, 100), right = still(Type.Point, width + 29, 100), bottom = still(Type.Point, 60, height + 39) }
  outside = { left = still(Type.Point, -11, 100), right = still(Type.Point, width + 31, 100), bottom = still(Type.Point, 60, height + 41) }
  above = still(Type.Point, 60, -5000)
  yield()
  for _, side in { "left", "right", "bottom" } do
    check("setDeleteClip, inside on the " .. side .. ": kept", inside[side].isDeleted, false)
    check("setDeleteClip, outside on the " .. side .. ": deleted", outside[side].isDeleted, true)
  end
  check("setDeleteClip, far above: kept", above.isDeleted, false)
  clear()
  Item.setDeleteClip(64, 64, 64, 64)
  Enemy.setDeleteClip(64, 64, 64, 64)
end

local function checkLooks()
  check("the render target is made", RenderTexture.create(TARGET), true)
  -- The small kinds are drawn at three quarters. An item above the playfield shows as a coloured marker at the top edge.
  -- (within a pixel: what a pixel at the rim gets depends on the graphics driver)
  local function near(got, want) return math.abs(got - want) <= 1 end
  for _, spec in BUILT_IN do
    local small = spec.name:find("Small") ~= nil
    still(spec.kind, 100, 100)
    local seen = look(100, 100)
    local size = if small then 12 else 15
    check(spec.name .. ": its size", near(seen.width, size) and near(seen.height, size), true)
    check(spec.name .. ": centred", near(seen.top, 100 - size // 2), true)
    check(spec.name .. ": its colour", hue(seen), spec.hue)
    clear()

    still(spec.kind, 100, -30)
    seen = look(100, 6)
    check(spec.name .. " above: the marker's width", near(seen.width, if small then 9 else 12), true)
    check(spec.name .. " above: at the top edge", near(seen.top, if small then 3 else 2), true)
    check(spec.name .. " above: its colour", hue(seen), spec.hue)
    clear()
  end
end

-- What an item sheet can say of its items (item_kinds.toml)
local function checkSheetKeys(player)
  check("a sheet with an unknown word is refused", Item.loadData(script.directory() .. "item_kinds_broken.toml"), false)
  check("a sheet of ph3 is refused", Item.loadData(script.directory() .. "items.txt"), false)
  check("the sheet is loaded", Item.loadData(script.directory() .. "item_kinds.toml"), true)

  local function shown(id, y)
    local item = Item.createUser(id, 100, y, 0)
    item.moveType = MoveType.None
    item.autoCollect = Enums.ItemAutoCollect.None
    local seen = look(100, math.max(y, 0))
    clear()
    return seen
  end
  check("no scale: as large as its picture", shown(1, 100).width, 8)
  check("scale = 2: twice that", shown(2, 100).width, 16)
  -- (the picture is plain red, 255)
  local function red(seen) return math.round(seen.red / (seen.width * seen.height)) end
  check("out_from: not yet", red(shown(3, 21)), 255)
  local out = shown(3, 19)
  check("out_color", red(out), 100)
  check("out_y", out.top, 8)
  check("without them there is no such picture", hue(shown(1, -30)), "nothing")

  for id, move in { [1] = MoveType.ToPosition, [4] = MoveType.Down, [5] = MoveType.ToPlayer, [6] = MoveType.None } do
    check("start_move of " .. id, Item.createUser(id, 60, 60, 0).moveType, move)
  end
  check("a target of its own comes before start_move", Item.createUser(4, 60, 60, 0, 90, 90).moveType, MoveType.ToPosition)
  clear()

  for id, want in {
    [1] = { score = 50, text = 1, event = true },
    [7] = { score = 0, text = 1, event = true },
    [8] = { score = 50, text = 0, event = true },
    [9] = { score = 50, text = 1, event = false },
  } do
    take()
    local score = Stage.getScore()
    Item.createUser(id, player.x, player.y, 50)
    yield()
    check("item " .. id .. ": the score it adds", Stage.getScore() - score, want.score)
    check("item " .. id .. ": score numbers", countOf(Type.ScoreText), want.text)
    check("item " .. id .. ": events", take(), if want.event then "get:0" else "")
    clear()
  end
end

-- The built-in items are sheet items too: they take what a script gives them, and a sheet may give them another look
local function checkBuiltInAsSheet(player)
  local big = still(Type.Point, 100, 100)
  big:setScale(2)
  check("a built-in item can be scaled", math.abs(look(100, 100).width - 30) <= 1, true)
  big:setScale(1)
  big:setColor(0, 0, 255)
  check("and coloured", look(100, 100).red, 0)
  check("and given a shader", big:setShader("builtin:sprite2d"), true)
  big.alpha = 0
  check("and faded", hue(look(100, 100)), "nothing")
  clear()
  check("a score number takes no shader", (Item.createScoreText(1, 100, 100) :: any):setShader("builtin:sprite2d"), false)
  clear()

  local item = still(Type.PointSmall, 100, 100)
  item.imageId = 1
  check("a built-in item keeps its picture", item.imageId, Type.PointSmall)
  clear()

  check("a sheet with a built-in item is loaded", Item.loadData(script.directory() .. "item_kinds_own.toml"), true)
  still(Type.PointSmall, 100, 100)
  check("a built-in item with a look of the script's", look(100, 100).width, 16)
  clear()
  take()
  local score = Stage.getScore()
  Item.create(Type.PointSmall, player.x, player.y, 60)
  yield()
  check("and rules of the script's", countOf(Type.ScoreText), 0)
  check("it still adds its score", Stage.getScore() - score, 60)
  check("and says what it is", take(), "get:" .. Type.PointSmall)
  clear()
  still(Type.Point, 100, 100)
  check("the others stay", math.abs(look(100, 100).width - 15) <= 1, true)
  clear()
end

local function bullets(count)
  for i = 1, count do
    Shot.fireOne(60 + i * 20, 60, { style = DS.BALL_M_RED, motion = Motion.linear { speed = 0, angle = 90 } })
  end
  frames(3)
end

local function toItems()
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
end

local function checkBonus(player)
  -- Drawn where the shot was, from its first frame on (nothing in the corner before it moves). A shot erased by another one becomes an
  -- item after everything has moved this frame, unlike those a script clears.
  Shot.fireOne(100, 100, { style = DS.BALL_M_RED, motion = Motion.linear { speed = 0, angle = 90 } })
  frames(3)
  local eraser = Shot.createPlayerShot(100, 100, 0, 270, 1, 1000, 1)
  eraser.eraseShots = true
  RenderTexture.render(TARGET, "items", true)
  frames(2)
  check("a new bonus item is drawn where the shot was", seenAt(100, 100).width > 8, true)
  check("and not in the corner", hue(seenAt(20, 20)), "nothing")
  eraser:delete()
  clear()

  -- 300 points, and 10 more for every 40 grazes; to the player at once, without an ItemGet
  for _, case in { { 0, 300 }, { 39, 309 }, { 42, 310 }, { 400, 400 } } do
    Stage.setGraze(case[1])
    bullets(2)
    take()
    local score = Stage.getScore()
    toItems()
    yield()
    check(case[1] .. " grazes: a bonus item for each shot", countOf(Type.Bonus), 2)
    check("bonus items fly to the player", (Item.all()[1] :: any).moveType, MoveType.ToPlayer)
    local waited = 0
    while countOf(Type.Bonus) > 0 and waited < 200 do
      yield()
      waited += 1
    end
    yield()
    check(case[1] .. " grazes: what they add", Stage.getScore() - score, 2 * case[2])
    check("bonus items raise no item event", take(), "")
    clear()
  end

  -- Bonus items of the script's own: a custom one, then a built-in one, then the engine's again
  check("an item no sheet has is refused", (pcall(Stage.setBonusItem, 999)), false)
  check("so is a score number", (pcall(Stage.setBonusItem, Type.ScoreText)), false)
  Stage.setGraze(10)
  for _, case in {
    { id = 11, move = MoveType.ToPosition, score = 70, event = "get:0 get:0" },
    { id = Type.Point, move = MoveType.ToPosition, score = 0, event = `get:{Type.Point} get:{Type.Point}` },
    { id = Type.Bonus, move = MoveType.ToPlayer, score = 302, event = "" },
  } do
    Stage.setBonusItem(case.id)
    bullets(2)
    toItems()
    yield()
    check("setBonusItem " .. case.id .. ": left by each shot", countOf(case.id), 2)
    local first = Item.all()[1]
    check("setBonusItem " .. case.id .. ": moves as its sheet says", first and first.moveType, case.move)
    take()
    local score = Stage.getScore()
    for _, item in Item.all() do item:collect() end
    yield()
    check("setBonusItem " .. case.id .. ": worth", Stage.getScore() - score, 2 * case.score)
    check("setBonusItem " .. case.id .. ": events", take(), case.event)
    clear()
  end

  Stage.setDefaultBonusItems(false)
  bullets(2)
  toItems()
  yield()
  check("no bonus items when they are off", #Item.all(), 0)
  Stage.setDefaultBonusItems(true)

  -- The player is hit: they are worth their points on the spot, and the others stop flying
  Stage.setGraze(0)
  bullets(3)
  toItems()
  local point = still(Type.Point, 200, 60)
  local awarded, kept = Item.createUser(10, 230, 60, 7), Item.createUser(1, 260, 60, 7)
  frames(2)
  point.movingToPlayer = true
  yield()
  take()
  local score = Stage.getScore()
  player:setInvincibilityFrame(0)
  player:kill()
  check("the player is hit", player.state ~= Enums.PlayerState.Normal, true)
  yield()
  check("player hit: bonus items are gone", countOf(Type.Bonus), 0)
  check("player hit: their score is added", Stage.getScore() - score, 907)
  check("player hit: a score number for each", countOf(Type.ScoreText), 4)
  check("on_player_down = award: taken", awarded.isDeleted, true)
  check("without it: not", kept.isDeleted, false)
  check("player hit: the others stop", point.movingToPlayer, false)
  check("player hit: and say so", take(), "get:0 cancel:" .. Type.Point .. ":" .. Enums.ItemCancelType.PlayerDead)
  clear()
end

return {
  mainLoop = function()
    frames(20)
    local player = Player.current()
    -- (the keys of the replay move nothing and bomb nothing)
    player:setSpeed(0, 0)
    player.forbidSpell = true
    player.forbidShot = true
    player.x, player.y = 192, 400
    player:setInvincibilityFrame(100000)
    Events.itemGet:connect(function(_, kind) table.insert(heard, "get:" .. kind) end)
    Events.itemCollect:connect(function(_, kind, why) table.insert(heard, "collect:" .. kind .. ":" .. why) end)
    Events.itemCancel:connect(function(_, kind, why) table.insert(heard, "cancel:" .. kind .. ":" .. why) end)
    yield()

    checkMovement(player)
    checkPickup(player)
    checkScoreText()
    checkCollecting()
    checkDeleteClip()
    checkLooks()
    checkSheetKeys(player)
    checkBuiltInAsSheet(player)
    checkBonus(player)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    Stage.closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
