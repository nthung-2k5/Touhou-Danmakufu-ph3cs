---
id: DOC-057
title: "Play stages from a package"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/scenes-and-packages.md]
related: [hud.md, transitions.md, replays.md]
---

<!-- page: DOC-057 -->
# Play stages from a package

**Goal:** a package that plays its stages one after the other, with pause, game over and continues.

**You need** to know [what a package is](../concepts/scenes-and-packages.md).

```mermaid
stateDiagram-v2
  [*] --> Running: start
  Running --> Paused: pause
  Paused --> Running: resume
  Running --> Held: ends, with holdWhenOver
  Held --> Running: continue (player out only)
  Held --> Closed: close, or another stage starts
  Running --> Closed: ends, without holdWhenOver
  Running --> Closed: terminate
  Closed --> [*]
```

## Start a stage and wait for its result

C#:

```csharp
[Script(ScriptType.Package, Title = "My game", Stage = false)]
public sealed class MyPackage : DanmakufuScript
{
    public override async DanmakuTask MainLoop()
    {
        StageResult result = await StartStage(new Stage1());
        if (result == StageResult.Cleared) result = await StartStage(new Stage2());
        Console.WriteLine(result == StageResult.Cleared ? "all clear" : "game over");
        CloseScript();
    }
}
```

Luau:

```lua
--@kind package
--@title My game
--@stage false

local Enums = require("@std/core/enums")
local Stages = require("@std/game/stages")

return {
  mainLoop = function()
    local here = script.directory()
    local result = Stages.play(here .. "Stage1.lua")
    if result == Enums.StageResult.Cleared then result = Stages.play(here .. "Stage2.lua") end
    print(if result == Enums.StageResult.Cleared then "all clear" else "game over")
    script.close()
  end,
}
```

| Result | When |
| --- | --- |
| `Cleared` | the stage's script and its tasks are done, and the player is still in play |
| `PlayerDown` | the player lost the last life |
| `Terminated` | the package ended it |

- **A cleared stage ends 300 frames after its script**, so that the last effects are seen.
- **One stage runs at a time.**
- `Stages.play` waits. `Stages.start` returns the run at once, as `StartStage` does in C#; wait for it with `Flow.await(run)`.
- Hide the stages from the script list: `Hidden = true` / `--@hidden true`.
- For another character, pass `player:` / `player = path`.

## Pause it

The package decides when. This watches the pause key while the stage runs:

```csharp
private async DanmakuTask PlayWithPause(StageRun run)
{
    while (!run.IsFinished)
    {
        if (Actions.Pause.IsPressed && !run.IsReplay)
        {
            run.Paused = true;
            PauseChoice choice = await PauseScreen.Show();
            run.Paused = false;
            if (choice != PauseChoice.Resume) run.Terminate();
        }
        await Wait.Frame;
    }
}
```

```lua
local Actions = require("@std/engine/actions")
local Pause = require("@std/ui/pause")

local function playWithPause(run)
  while not run:isFinished() do
    if Actions.pressed("pause") and not run:isReplay() then
      run:setPaused(true)
      local choice = Pause.run()          -- "resume", "end" or "retry"
      run:setPaused(false)
      if choice ~= "resume" then run:terminate() end
    end
    yield()
  end
end
```

While it is paused, nothing of the stage moves. The package goes on, so its music does too. **A stage that plays a replay cannot be paused.**

A stage started from the script list has the pause menu already.

## Hold it for a game over screen

Without more, a stage's objects are gone when it ends. Hold it, and the last picture stays, frozen, for your screen to go over:

```csharp
StageRun run = StartStage(new Stage1(), holdWhenOver: true);
StageResult result = await run;
var text = new Text { Content = result == StageResult.Cleared ? "Stage clear" : "Game over", DrawLayer = "menu", Position = new(100, 200), FontSize = 40 };
await Wait.Frames(180);
text.Delete();
run.Close();                          // now the stage's objects go
```

```lua
local Stages = require("@std/game/stages")
local run = Stages.start(script.directory() .. "Stage1.lua", { holdWhenOver = true })
local result = Flow.await(run)
local text = Objects.Text.new{
  content = if result == Enums.StageResult.Cleared then "Stage clear" else "Game over",
  drawLayer = "menu", position = Types.vec2(100, 200), fontSize = 40,
}
task.wait(180)
text:delete()
run:close()                           -- now the stage's objects go
```

- **Starting the next stage closes a held one.**
- A stage whose player is out is held at once. To let it go on for a moment, the stage sets `Stage.GameOverDelay` / calls `Stage.setGameOverDelay(frames)`.

## Offer a continue

A held stage whose player went out can go on from where it stopped:

```csharp
StageRun run = StartStage(new Stage1(), new StageReplay(), holdWhenOver: true);
while (await run == StageResult.PlayerDown && run.Continues < 3)
{
    var menu = new TextMenu(["Continue", "Give up"], 160, 220);
    int choice;
    while ((choice = menu.Update()) < 0) await Wait.Frame;
    menu.Delete();
    if (choice != 0 || !run.Continue(lives: 2)) break;
}
run.Close();
```

```lua
local Stages = require("@std/game/stages")
local TextMenu = require("@std/ui/textmenu").TextMenu
local run = Stages.start(script.directory() .. "Stage1.lua", { holdWhenOver = true })
while Flow.await(run) == Enums.StageResult.PlayerDown and run:continues() < 3 do
  local menu = TextMenu.new({ "Continue", "Give up" }, 160, 220)
  local choice: number?
  repeat
    yield()
    choice = menu:update()
  until choice
  menu:delete()
  if choice ~= 1 or not run:continue(2) then break end
end
run:close()
```

`Continue` returns false for a stage that was cleared, that is not held, or that plays a replay. **A run that was continued cannot be saved as a replay**
([Save and play replays](replays.md)).

## Carry score and lives to the next stage

Every stage starts afresh: score 0, 2 lives, 3 bombs, power 1. To go on, hand over how the last one ended:

```csharp
StageRun first = StartStage(new Stage1(), holdWhenOver: true);
if (await first == StageResult.Cleared)
    await StartStage(new Stage2(), carry: first.EndState);

// a practice mode: only power is different
await StartStage(new Stage2(), carry: new StageState { Power = 4 });
```

```lua
local Stages = require("@std/game/stages")
local here = script.directory()
local first = Stages.start(here .. "Stage1.lua", { holdWhenOver = true })
if Flow.await(first) == Enums.StageResult.Cleared then
  Stages.play(here .. "Stage2.lua", { carry = first:endState() })
end

-- a practice mode: only power is different
Stages.play(here .. "Stage2.lua", { carry = { power = 4 } :: Stages.Carry })
```

- **The player's place is carried too.** To start in the usual place, take it out: `first.EndState with { X = null, Y = null }` / `state.x, state.y = nil, nil`.
- The state can be read once the stage has ended; before, it is an error. It stays after the stage is closed, so a retry can use it again.
- After a game over, `Life` is below 0. Set it before you carry that state on.

## Carry your own values

Values of your own, such as a gauge or a chosen difficulty, go into [common data](save-data.md). It outlasts the stages. **Name the area when you start each
stage**, or replays start with whatever the area holds when they are watched:

```csharp
CommonData.Areas["run"].Set("gauge", 0);                                  // a new game
var recording = new StageReplay();
await StartStage(new Stage1(), recording, carryAreas: ["run"]);
```

```lua
local CommonData = require("@std/engine/commondata")
local Replay = require("@std/engine/replayfiles")
local Stages = require("@std/game/stages")
CommonData.area("run"):set("gauge", 0)                                    -- a new game
local recording = Replay.newStage()
Stages.play(script.directory() .. "Stage1.lua", { replay = recording, carryAreas = { "run" } })
```

## Start from the command line

While you build a game you want to begin at the stage you are working on. Pass it after `--`, and read it in the package:

```powershell
./th_dnh_ph3cs -- stage=2
```

```csharp
int first = 1;
foreach (string argument in GameSystem.Arguments)
    if (argument.StartsWith("stage=") && int.TryParse(argument["stage=".Length..], out int number)) first = number;
```

```lua
local System = require("@std/engine/system")
local first = 1
for _, argument in System.arguments() do
  first = tonumber(string.match(argument, "^stage=(%d+)$")) or first
end
```

**A stage cannot read them itself**, as its replay does not know them. If the stage needs a value, put it in common data and
[carry that area](#carry-your-own-values). More: [Command line](../reference/command-line.md#script-arguments).

Next: [keep one HUD across the stages](hud.md) and [change stages without a black frame](transitions.md).
