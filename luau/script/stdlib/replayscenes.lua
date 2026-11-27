-- The replay screens: picking a saved replay to watch (ExRumia_Package_ReplaySelectScene.txt) and saving the run that just ended
-- (Default_ReplaySaveScene.txt) - choosing a slot, then entering a name on a character grid. Each is written as one function that
-- waits as it goes: call it from a task and it returns when the screen is done.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Player = require("@std/player")
local Menus = require("@std/textmenu")
local Replay = require("@std/replayfiles")

local TextMenu, DirectionPad = Menus.TextMenu, Menus.DirectionPad
local KeyState, VirtualKey, RenderLayer = Enums.KeyState, Enums.VirtualKey, Enums.RenderLayer
local makeText = TextMenu.makeText

local ReplayScenes = {}

local FIRST_SLOT, LAST_SLOT = 1, 99

local CHAR_ROWS = {
  "ABCDEFGHIJKLMNOP",
  "QRSTUVWXYZ.,:;_@",
  "abcdefghijklmnop",
  "qrstuvwxyz+-/*=%",
  "0123456789!?'\"$",
  "(){}[]<>&#|~^  ",
}

-- Same cells, full width, as the original draws them; the last cell is the "end" button
local VIEW_ROWS = {
  "ＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰ",
  "ＱＲＳＴＵＶＷＸＹＺ．，：；＿＠",
  "ａｂｃｄｅｆｇｈｉｊｋｌｍｎｏｐ",
  "ｑｒｓｔｕｖｗｘｙｚ＋－／＊＝％",
  "０１２３４５６７８９！？’”＄",
  "（）｛｝［］＜＞＆＃｜～＾　　",
}

local GRID_COLUMNS = 16
local MAX_NAME = 8

-- The characters of a UTF-8 string, as a list
local function characters(text)
  local list = {}
  for _, codepoint in utf8.codes(text) do list[#list + 1] = utf8.char(codepoint) end
  return list
end

local VIEW_CELLS = {}
for y, row in ipairs(VIEW_ROWS) do VIEW_CELLS[y] = characters(row) end

-- "01 name     2026/11/08 15:07 000000053725" (the player's name too when asked)
local function describe(slot, withPlayer)
  local text = string.format("%02d %-8s %s %012d", slot.index, slot.userName, slot.date, slot.totalScore)
  if withPlayer then text = text .. string.format(" %-8s", slot.playerName) end
  return text
end

-- The picture behind a screen, dimmed (the originals dim the screen they came from). With no picture the layer's own backdrop (the
-- stage's last frame) is dimmed instead.
local function dim(background)
  local image = Objects.Sprite2D.new { layer = RenderLayer.Stage, renderPriority = 0.01 }
  image.destRect = Types.rect(0, 0, 640, 480)

  if background ~= "" then
    image.layer = RenderLayer.Background
    image.alpha = 64
    image:setTexture(background)
    image.sourceRect = Types.rect(0, 0, 640, 480)
  else
    image.color = Types.rgb(0, 0, 0)
    image.alpha = 191
  end
  return image
end

local function waitUntilFree(key)
  while Player.getKeyState(key) ~= KeyState.Free do yield() end
end

-- Lists the replays saved under `storeName` and returns the one the player picks (a replay file, see replayfiles.lua), or nil when
-- they cancel. The others are released.
function ReplayScenes.select(storeName, background)
  local PER_PAGE = 20

  local list = Replay.list(storeName)
  local infos = {}
  for i, file in ipairs(list) do infos[i] = file:info() end

  local image = dim(background or "")
  local header = makeText("リプレイ選択", 16, 16, 24)

  local rows = {}
  for i = 0, PER_PAGE - 1 do rows[i] = makeText("", 32, 64 + 16 * i, 14, 1) end
  local glow = makeText("", 32, 64, 14, 1)
  glow.blendMode = Enums.BlendMode.AddRgb

  local empty = makeText(#list == 0 and "No Data" or "", 32, 64, 14, 1)

  local pageMax = math.max((#list - 1) // PER_PAGE, 0)
  local page, cursor = 0, 0
  local shown = ""

  local function showPage()
    for i = 0, PER_PAGE - 1 do
      local info = infos[page * PER_PAGE + i + 1]
      rows[i].content = info and describe(info, true) or ""
    end
  end
  showPage()

  local function countOnPage()
    if #list == 0 then return 0 end
    return page == pageMax and #list - page * PER_PAGE or PER_PAGE
  end

  -- The key that brought us here has to be let go of first
  waitUntilFree(VirtualKey.Ok)

  local pad = DirectionPad.new(20, 5)
  local chosen = nil
  while true do
    local onPage = countOnPage()

    if Player.getKeyState(VirtualKey.Ok) == KeyState.Push and onPage > 0 then
      chosen = page * PER_PAGE + cursor + 1
      break
    end
    if Player.getKeyState(VirtualKey.Cancel) == KeyState.Push then break end

    local dx, dy = pad:update()
    cursor = cursor + dy
    if dx ~= 0 then
      page = page + dx
      if page < 0 then
        page = pageMax
      elseif page > pageMax then
        page = 0
      end
      showPage()
      onPage = countOnPage()
    end

    if onPage > 0 then
      if cursor < 0 then
        cursor = onPage - 1
      elseif cursor >= onPage then
        cursor = 0
      end
    else
      cursor = 0
    end

    -- The glow repeats the selected row
    glow.visible = onPage > 0
    if onPage > 0 then
      glow.position = Types.vec3(32, 64 + 16 * cursor, 0)
      local text = rows[cursor].content
      if text ~= shown then
        shown = text
        glow.content = text
      end
    end

    yield()
  end

  for i = 0, PER_PAGE - 1 do rows[i]:delete() end
  glow:delete()
  empty:delete()
  header:delete()
  image:delete()

  for i, file in ipairs(list) do
    if i ~= chosen then file:release() end
  end
  return chosen and list[chosen] or nil
end

-- Asks for a slot and a name and files `file` (a replay file; by default the run that just ended) there under `storeName`. Cancel on
-- the slot list saves nothing. Returns true if a replay was saved.
function ReplayScenes.save(storeName, background, file)
  local madeHere = file == nil
  file = file or Replay.fromLastRun()
  if not file then return false end

  local PER_PAGE = 10
  local slotCount = LAST_SLOT - FIRST_SLOT + 1
  local pageMax = math.max((slotCount - 1) // PER_PAGE, 1)
  local lastPageCount = slotCount // PER_PAGE -- the last page is not full

  local image = dim(background or "")

  -- ---- slot selection ----
  local existing = replay.slots(storeName)

  local rows = {}
  for i = 0, PER_PAGE - 1 do rows[i] = makeText("", 64, 64 + 30 * i, 18) end
  local glow = makeText("", 64, 64, 18)
  glow.blendMode = Enums.BlendMode.AddRgb

  local page, cursor = 0, 0
  local shown = ""

  local function showPage()
    for i = 0, PER_PAGE - 1 do
      local index = page * PER_PAGE + i + 1
      rows[i].visible = not (page == pageMax and i >= lastPageCount)
      if index <= LAST_SLOT then
        local slot = existing[index]
        rows[i].content = string.format("%02d ", index) .. (slot and describe(slot, false) or "No Data")
      else
        rows[i].content = ""
      end
    end
  end
  showPage()

  waitUntilFree(VirtualKey.Ok)

  local pad = DirectionPad.new(20, 10)
  local slot = 0
  while slot == 0 do
    local onPage = page == pageMax and lastPageCount or PER_PAGE

    if Player.getKeyState(VirtualKey.Ok) == KeyState.Push then
      slot = page * PER_PAGE + cursor + 1
      break
    end
    if Player.getKeyState(VirtualKey.Cancel) == KeyState.Push then break end

    local dx, dy = pad:update()
    cursor = cursor + dy
    if dx ~= 0 then
      page = page + dx
      if page < 0 then
        page = pageMax
      elseif page > pageMax then
        page = 0
      end
      showPage()
      onPage = page == pageMax and lastPageCount or PER_PAGE
    end
    if cursor < 0 then
      cursor = onPage - 1
    elseif cursor >= onPage then
      cursor = 0
    end

    glow.position = Types.vec3(64, 64 + 30 * cursor, 0)
    local text = rows[cursor].content
    if text ~= shown then
      shown = text
      glow.content = text
    end

    yield()
  end

  for i = 0, PER_PAGE - 1 do rows[i]:delete() end
  glow:delete()

  -- ---- name entry ----
  local saved = false
  if slot ~= 0 then
    local name = ""
    local nameText = makeText("", 160, 96, 28)
    local caret = makeText("_", 160, 96, 28)
    local hint = makeText("名前を入力", 120, 160, 18)

    local cells = {}
    for y = 0, #CHAR_ROWS - 1 do
      cells[y] = {}
      for x = 0, GRID_COLUMNS - 1 do
        local view = VIEW_CELLS[y + 1][x + 1] or ""
        if y == #CHAR_ROWS - 1 and x == GRID_COLUMNS - 1 then view = "終了" end
        cells[y][x] = makeText(view, 120 + x * 24, 200 + y * 24, 22)
      end
    end
    local cellGlow = makeText(cells[0][0].content, 120, 200, 22)
    cellGlow.blendMode = Enums.BlendMode.AddRgb

    local cx, cy = 0, 0
    waitUntilFree(VirtualKey.Ok)

    local cellPad = DirectionPad.new(20, 10)
    local done = false
    while not done do
      if Player.getKeyState(VirtualKey.Ok) == KeyState.Push then
        if cx == GRID_COLUMNS - 1 and cy == #CHAR_ROWS - 1 then
          -- The end button: an empty name becomes "No Name" and has to be confirmed once more
          if #name == 0 then
            name = "No Name"
          else
            done = true
          end
        elseif #name < MAX_NAME then
          local row = CHAR_ROWS[cy + 1]
          name = name .. (cx < #row and string.sub(row, cx + 1, cx + 1) or " ")
        end
      end
      if Player.getKeyState(VirtualKey.Cancel) == KeyState.Push and #name > 0 then name = string.sub(name, 1, #name - 1) end

      if nameText.content ~= name then nameText.content = name end
      caret.visible = #name < MAX_NAME
      caret.position = Types.vec3(160 + #name * 17, 96, 0)

      local dx, dy = cellPad:update()
      cx = (cx + dx + GRID_COLUMNS) % GRID_COLUMNS
      cy = (cy + dy + #CHAR_ROWS) % #CHAR_ROWS
      cellGlow.position = Types.vec3(120 + cx * 24, 200 + cy * 24, 0)
      if cellGlow.content ~= cells[cy][cx].content then cellGlow.content = cells[cy][cx].content end

      yield()
    end

    saved = file:save(storeName, slot, name) == true

    for y = 0, #CHAR_ROWS - 1 do
      for x = 0, GRID_COLUMNS - 1 do cells[y][x]:delete() end
    end
    cellGlow:delete()
    nameText:delete()
    caret:delete()
    hint:delete()
  end

  image:delete()
  if madeHere then file:release() end
  return saved
end

return ReplayScenes
