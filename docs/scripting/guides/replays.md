---
id: DOC-060
title: "Save and play replays"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/determinism.md, play-stages.md]
related: [../concepts/determinism.md]
---

<!-- page: DOC-060 -->
# Save and play replays

**Goal:** let the player save a run and watch it again.

**You need** to know [why replays work](../concepts/determinism.md), and a [package that plays stages](play-stages.md).

A replay holds the random seed and the keys of every frame. The stage is played again from them.

## Record a stage

Start the stage with an empty recording. It fills while the stage runs:

```csharp
var first = new StageReplay();
StageRun run = StartStage(new Stage1(), first, holdWhenOver: true);
await run;
var second = new StageReplay();
await StartStage(new Stage2(), second, carry: run.EndState);
```

```lua
local Replay = require("@std/engine/replayfiles")
local Stages = require("@std/game/stages")
local here = script.directory()

local first = Replay.newStage()
local run = Stages.start(here .. "Stage1.lua", { replay = first, holdWhenOver = true })
Flow.await(run)
local second = Replay.newStage()
Stages.play(here .. "Stage2.lua", { replay = second, carry = run:endState() })
```

Use one recording for each stage. What you carry in is recorded with it. Name the [common data](play-stages.md#carry-your-own-values) your stages depend on.

A stage from the script list is recorded by the engine, which offers to save it at the end.

## Save a run with the built-in screen

Put the recordings into one file, in order, and let the player choose a slot and a name:

```csharp
private async DanmakuTask SaveRun(List<StageReplay> stages, string player)
{
    var saved = new ReplayFile { PlayerName = player };
    foreach (StageReplay stage in stages)
    {
        saved.Stages.Add(stage);
        saved.TotalScore += stage.EarnedScore;       // without what was carried in
    }
    if (saved.CanSave) await ReplayScenes.Save(new ReplayStore("MyGame"), ScriptDirectory + "menu.png", saved);
}
```

```lua
local Replay = require("@std/engine/replayfiles")
local ReplayScenes = require("@std/ui/replayscenes")

local function saveRun(stages: { Replay.StageReplay }, playerName: string)
  local file = Replay.newFile(playerName)
  for _, stage in stages do file:addStage(stage) end   -- adds the stage's score too
  if file:canSave() then ReplayScenes.save("MyGame", script.directory() .. "menu.png", file) end
  file:release()
end
```

> **A run that was continued cannot be saved.** The keys after the continue are not in it. `CanSave` / `canSave()` says so, and saving is refused.

The files are `replay/MyGame_replay01.rpy` to `99`. Pick a store name that no other game uses. To save without a screen, use
`new ReplayStore("MyGame").Save(saved, index: 1)` / `file:save("MyGame", 1, "NAME")`.

## List and play saved replays

```csharp
ReplayFile? picked = null;
await ReplayScenes.Select(new ReplayStore("MyGame"), ScriptDirectory + "menu.png", chosen => picked = chosen);
if (picked is not null)
{
    DanmakufuScript[] stages = [new Stage1(), new Stage2()];      // the stages in the order they were recorded
    for (int i = 0; i < picked.Stages.Count && i < stages.Length; i++)
        await StartStage(stages[i], picked.Stages[i]);
}
```

```lua
local ReplayScenes = require("@std/ui/replayscenes")
local Stages = require("@std/game/stages")
local here = script.directory()
local picked = ReplayScenes.select("MyGame", here .. "menu.png")
if picked then
  for i, name in { "Stage1.lua", "Stage2.lua" } do            -- the stages in the order they were recorded
    local stage = picked:stage(i)
    if not stage then break end
    Stages.play(here .. name, { replay = stage })
  end
  picked:release()
end
```

<!-- TODO(visual): screenshot of the built-in replay select screen. -->

- A recording that is already filled is played instead of recorded.
- It cannot be paused or continued. Give the player a way out: end the run with `Terminate()` / `terminate()` on the cancel key.
- Start it with the same player character. Keep the character's id in the file, with `SetUserData` / `setUserData`.
- **While a replay plays, Luau scripts cannot write files.** In C#, do not save scores when `run.IsReplay` is true.

## Refuse replays of changed programs

A replay keeps a fingerprint of every [bullet program](../bullet-programs.md) its stage ran. If a program file has changed since, **the engine refuses to
play it**, because it would go differently. The error names the file. In Luau you can ask before:

```lua
local Replay = require("@std/engine/replayfiles")
local file = Replay.load("MyGame", 1)
local why = file and file:checkPrograms()
if why then warn(why) end
```

For your own scripts there is no such check. A replay of a changed stage plays, but wrongly. Keep the version of your game in the file and compare it:

```csharp
file.SetUserData("version", 3);
if (file.GetUserData("version", 0) != 3) Console.WriteLine("made with another version of the game");
```

```lua
local Replay = require("@std/engine/replayfiles")
local file = Replay.newFile("Reimu")
file:setUserData("version", 3)
if file:getUserData("version", 0) ~= 3 then print("made with another version of the game") end
```

While you develop, `--replay-ignore-program-hash` plays such replays all the same. See [Command line](../reference/command-line.md).

## Make your own replay menu

List the files and show them as you like:

```csharp
var store = new ReplayStore("MyGame");
List<ReplayFile> files = store.LoadAll();
string[] rows = [.. files.Select(saved => $"{saved.Index:00}  {saved.UserName}  {saved.Date:yyyy/MM/dd}  {saved.TotalScore:N0}")];
if (rows.Length > 0)
{
    var menu = new TextMenu(rows, x: 60, y: 60, pitch: 24);
    int choice;
    while ((choice = menu.Update()) < 0) await Wait.Frame;
    menu.Delete();
    await StartStage(new Stage1(), files[choice].Stages[0]);
}
```

```lua
local Replay = require("@std/engine/replayfiles")
local TextMenu = require("@std/ui/textmenu").TextMenu
local files = Replay.list("MyGame")
local rows = {}
for i, file in files do
  local info = file:info()
  rows[i] = string.format("%02d  %s  %s  %d", info.index, info.userName, info.date, info.totalScore)
end
if #rows > 0 then
  local menu = TextMenu.new(rows, 60, 60, 24)
  local choice: number?
  repeat
    yield()
    choice = menu:update()
  until choice
  menu:delete()
  local stage = files[choice :: number]:stage(1)
  for _, file in files do file:release() end        -- the engine holds each file until you release it
end
```

A damaged file is left out of the list. For all 99 slots, the empty ones too, Luau has `Replay.slots("MyGame")`; in C# call `store.Load(index)` for each.
