---
id: DOC-058
title: "Keep one HUD across stages"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [play-stages.md]
related: [play-stages.md]
---

<!-- page: DOC-058 -->
# Keep one HUD across stages

**Goal:** a display of your own for score, lives and the boss, that stays on screen from stage to stage.

**You need** a [package that plays stages](play-stages.md).

```text
 +---------------------------------------------------------+
 |  +--------------------------+                           |
 |  | [==== life bar ====]  42 |<- boss part               |
 |  |                          |   CreateBoss, UpdateBoss  |
 |  |                          |                           |
 |  |        playfield         |   Score  0123456789  <----+-- panel
 |  |                          |   Graze  000123           |   CreatePanel, UpdatePanel
 |  |   Spell card bonus       |<- OnSpellGained           |
 |  |                          |   Player ***              |
 |  |                          |   Spell  ***              |
 |  +--------------------------+                           |
 |          frame artwork: also the panel                  |
 +---------------------------------------------------------+
```

A stage by itself gets the engine's HUD and loses it when it ends. A package can own one instead.

## Keep the default HUD

```csharp
[Script(ScriptType.Package, Title = "My game", Stage = false)]
public sealed class MyPackage : DanmakufuScript
{
    public MyPackage() => Hud = new DefaultHud();

    public override async DanmakuTask MainLoop() => await StartStage(new Stage1());
}
```

```lua
--@kind package
--@title My game
--@stage false

local Hud = require("@std/ui/hud")
local Stages = require("@std/game/stages")

return {
  hud = Hud.Default.new(),
  mainLoop = function() Stages.play(script.directory() .. "Stage1.lua") end,
}
```

It shows while a stage plays or is held, and hides otherwise.

> **Only a package can have one.** In C#, setting `Hud` in a stage throws. In Luau, a stage that returns a `hud` does not start.

## Replace its panel

Derive from the default HUD, and give the panel new contents. The boss part stays as it is:

```csharp
public sealed class MyHud : DefaultHud
{
    private Text _score = null!;

    protected override void CreatePanel() =>                  // once
        _score = new Text { DrawLayer = "panel.text", Position = new(428, 48), FontSize = 18 };

    protected override void UpdatePanel(HudState state) =>    // every frame, after the stage
        _score.Content = $"Score {state.Score:N0}\nLives {Math.Max(state.Life, 0):0}\nBombs {state.Spell:0}";
}
```

```lua
local Hud = require("@std/ui/hud")
local MyHud = Hud.define(Hud.Default)

function MyHud:createPanel()                  -- once
  self.score = Objects.Text.new{ drawLayer = "panel.text", position = Types.vec2(428, 48), fontSize = 18 }
end

function MyHud:updatePanel(state)             -- every frame, after the stage
  self.score.content = `Score {state.score}\nLives {math.max(state.life, 0)}\nBombs {state.spell}`
end
```

Use it with `Hud = new MyHud()` / `hud = MyHud.new()`.

> **Make objects in `CreatePanel` or `Create`**, not in a constructor, a field initialiser or `new()`. Only there do they belong to the HUD. Others may be
> taken away with a stage.

> **A HUD only shows.** If it changes the stage, or draws from the stage's random numbers, replays go wrong.

Your panel replaces the frame artwork too. To have a picture around the playfield, make a sprite on the layer `panel`.

## Replace the boss display

`state.Boss` is the fight that is running, or null / nil:

```csharp
public sealed class PlainBossHud : DefaultHud
{
    private Text _timer = null!;

    protected override void CreateBoss() =>
        _timer = new Text { DrawLayer = "hud", Position = new(170, 8), FontSize = 24, Visible = false };

    protected override void UpdateBoss(HudState state)
    {
        _timer.Visible = state.Boss is { IsActive: true, TimerSeconds: > 0 };
        if (state.Boss is { } boss) _timer.Content = $"{boss.TimerSeconds}";
    }

    protected override void OnSpellGained(long bonus) { }      // no bonus text
}
```

```lua
local Hud = require("@std/ui/hud")
local PlainBossHud = Hud.define(Hud.Default)

function PlainBossHud:createBoss()
  self.timer = Objects.Text.new{ drawLayer = "hud", position = Types.vec2(170, 8), fontSize = 24, visible = false }
end

function PlainBossHud:updateBoss(state)
  local seconds = if state.boss then (state.boss :: any):timerSeconds() else 0
  self.timer.visible = seconds > 0
  self.timer.content = tostring(seconds)
end

function PlainBossHud:spellGained(bonus) end                   -- no bonus text
```

What else you can ask a fight for is in the reference: [C#](../csharp/api/bossscene.md), [Luau](../luau/api/README.md).

## Start from nothing

Derive from `Hud` itself for a HUD that draws nothing of the engine's:

```csharp
public sealed class SmallHud : Hud
{
    private Text _graze = null!;

    protected override void Create() => _graze = new Text { DrawLayer = "panel.text", Position = new(428, 48) };

    protected override void OnStageStarted() => Events.Graze.Connect(_ => AddTask(Pulse()));   // connect again for each stage

    protected override void Update(HudState state) => _graze.Content = $"Graze {state.Graze}";

    private IEnumerable<Yield> Pulse() { yield return _graze.TweenAlpha(255, 10).From(96); }
}
```

```lua
local Hud = require("@std/ui/hud")
local Tween = require("@std/draw/tween")
local SmallHud = Hud.define()

function SmallHud:create()
  self.graze = Objects.Text.new{ drawLayer = "panel.text", position = Types.vec2(428, 48) }
end

function SmallHud:stageStarted()              -- connect again for each stage
  Events.graze:connect(function()
    self:spawn(function() Tween.play(self.graze, { alpha = 255 }, 10, { from = { alpha = 96 } }) end)
  end)
end

function SmallHud:update(state) self.graze.content = "Graze " .. state.graze end
```

Tasks started with the HUD's own `AddTask` / `self:spawn` go on from stage to stage. Listeners of stage events do not.

## Hide it for one stage

- **For a whole stage**, such as an ending: `CustomHud = true` / `--@customHud true` in that stage's script. It then draws whatever it wants itself.
- **For a while:** set the HUD's `Visible` / `visible` to false, and to true again.

```lua
local Hud = require("@std/ui/hud")
local hud = Hud.Default.new()
hud.visible = false
```
