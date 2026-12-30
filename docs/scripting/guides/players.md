---
id: DOC-045
title: "Write a player character"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/scenes-and-packages.md, events.md, hit-areas.md]
related: [../concepts/determinism.md, sprites.md]
---

<!-- page: DOC-045 -->
# Write a player character

**Goal:** a character of your own, with its picture, speeds, shots and bomb.

**You need** to know [how a stage runs](../concepts/scenes-and-packages.md), [stage events](events.md) and [hit areas](hit-areas.md).

The engine moves the player, checks its hits, counts lives and bombs, and decides when a bomb may be used. Your script gives it its looks and shots, and does
what the bomb does.

```text
 hit                15 frames                120 frames
  |---- deathbomb window ----|---------- away from the field ----------|---- play goes on ---->
  |                          |                                         |
 PlayerHit                  PlayerShootdown                           PlayerRebirth
 state Hit                  a life is lost, state Down                 state Normal: refill bombs,
  |                                                                    make the player invincible
  '-- bomb key: PlayerSpell, state Normal again, no life lost
```

## Declare the player

C#: derive from `PlayerScript`. `Create` makes the player; `Run` starts its tasks.

```csharp
[Script(ScriptType.Player, Id = "Aya", Title = "Aya", Text = "Fast, with a narrow shot", ReplayName = "Aya")]
public sealed class AyaPlayer : PlayerScript
{
    public override void Create()
    {
        Player = Player.Create();
        Player.Animate(ScriptDirectory + "aya.anim");

        Events.PlayerRebirth.Connect(() =>
        {
            Player.Spell = 3;
            Player.SetInvincibilityFrame(180);
        });
    }

    public override void Run(TaskManager tasks) { }

    private const string ScriptDirectory = "script/player/aya/";
}
```

Luau: a file that returns a table with `new`. The object has `create` and `run`.

```lua
--@kind player
--@id Aya
--@title Aya
--@text Fast, with a narrow shot
--@replayName Aya

local Events = require("@std/events")
local Player = require("@std/player")

local AyaPlayer = {}
AyaPlayer.__index = AyaPlayer

function AyaPlayer.new() return setmetatable({}, AyaPlayer) end

function AyaPlayer:create()
  local player = Player.create()
  self.player = player
  player:animate(script.directory() .. "aya.anim")

  Events.playerRebirth:connect(function()
    player.spell = 3
    player:setInvincibilityFrame(180)
  end)
end

function AyaPlayer:run() end

return AyaPlayer
```

> **Connect listeners in `Create` / `create`.** The stage drops every earlier connection when it starts, and calls this right after. It runs before the
> stage script's `Initialize`.

- The character then stands in the player list of every script that does not name its players.
- **To name them**, list ids in the stage: `Players = ["Aya"]` / `--@players Aya`. A stage only finds players in its own language.
- The engine does **not** refill bombs or give invincibility after a miss. That is what the listener above is for.
- The picture is an [animation file](../reference/anim-files.md), so that it can lean while moving. See
  [Animate an enemy or the player](sprites.md#animate-an-enemy-or-the-player).

## Set speeds and hitbox

In `Create` / `create`, after the player is made. Speeds are pixels per frame, normal and focused:

```csharp
player.WalkSpeed = (4.5, 1.8);
player.Collider(Collider.Circle(1), graze: 20);    // the hitbox has to be a circle
player.SetItemPickupRadius(32);
```

```lua
local Parts = require("@std/playerparts")
Parts.movement(player, { speed = 4.5, focused = 1.8 })
player:collider{ hitbox = Collider.circle(1), graze = 20 }   -- the hitbox has to be a circle
player.itemScope = 32
```

Without a hitbox the player cannot be hit. Lives, bombs and power belong to the stage: at its start they are 2, 3 and 1, or
[what the run before left](play-stages.md#carry-score-and-lives-to-the-next-stage).

## Shoot in bursts

The burst controller is what the default player uses. A tap fires one burst; holding the key fires burst after burst.

1. Load the player's [shot sheet](../reference/shot-item-sheets.md).
2. Describe a volley: speed, angle, damage, how many enemies a shot goes through, and the graphic's id.
3. Run the controller as a task.

```csharp
private BurstFire _shot = null!;

public override void Create()
{
    Shot.LoadPlayerShotData("script/player/aya/shots.toml");
    Player = Player.Create();
    _shot = new BurstFire
    {
        Period = 5,         // a volley every 5 frames
        Length = 30,        // for 30 frames
        OffsetY = -16,
        Unfocused = [new(15, 265, 1.5, 2, 1), new(15, 270, 1.7, 3, 1), new(15, 275, 1.5, 2, 1)],
        Focused = [new(15, 270, 4, 1, 2)],
    };
}

public override void Run(TaskManager tasks) => tasks.Add(_shot.Run(Player));
```

```lua
local Parts = require("@std/playerparts")
Shot.loadPlayerShotData("script/player/aya/shots.toml")
local shot = Parts.burst{
  period = 5,           -- a volley every 5 frames
  length = 30,          -- for 30 frames
  offsetY = -16,
  unfocused = {
    { speed = 15, angle = 265, damage = 1.5, penetration = 2, graphic = 1 },
    { speed = 15, angle = 275, damage = 1.5, penetration = 2, graphic = 1 },
  },
  focused = { { speed = 15, angle = 270, damage = 4, penetration = 1, graphic = 2 } },
}
task.spawn(shot.run, shot, player)
```

For any other shot, fire it yourself with `Shot.CreatePlayerShot(x, y, speed, angle, damage, penetration, graphic)` / `Shot.createPlayerShot(...)` in a task
that looks at the shot action. Fire only while the state is `Normal`.

## Write the bomb as a scene

`PlayerSpell` means: the key was pressed, a bomb was there, and it has been taken. Your scene does the rest.

1. Make the player invincible.
2. Make the [bomb area](hit-areas.md#make-a-bomb-area) and the effects.
3. **Call `EndSpell()` / `endSpell()` at the end.** Until then the bomb key does nothing. If you forget it, the player bombs only once in a stage.

```csharp
public sealed class LightBomb(Player player) : Scene<bool>
{
    protected override async DanmakuTask<bool> Play()
    {
        player.SetInvincibilityFrame(240);
        if (SpellArea.Create() is { } light)
        {
            light.Damage = 5;
            for (int i = 0; i < 180; i++)
            {
                light.SetCircle(player.X, player.Y, Math.Min(i * 4, 200));
                await Wait.Frame;
            }
            light.Delete();
        }
        player.EndSpell();
        return true;
    }
}
```

Start it from the listener, in `Create`:

```text
Events.PlayerSpell.Connect(() =>
{
    StageFramework.CountBomb();
    StartScene(new LightBomb(Player));
});
```

```lua
local SpellArea = require("@std/spellarea")
local State = require("@std/framework_state")

local function lightBomb(player)
  player:setInvincibilityFrame(240)
  local light = SpellArea.create()
  if light then
    light.damage = 5
    for i = 0, 179 do
      light:setCircle(player.x, player.y, math.min(i * 4, 200))
      yield()
    end
    light:delete()
  end
  player:endSpell()
end

Events.playerSpell:connect(function()
  State.playerBombs += 1
  Scene.start(lightBomb, player)
end)
```

As a scene, the bomb takes every task it started with it when it ends.

## Report bombs and misses

A spell card counts as captured when the player neither bombed nor was shot down in it. **The boss scene learns that only from your script:**

```csharp
Events.PlayerSpell.Connect(StageFramework.CountBomb);
Events.PlayerShootdown.Connect(StageFramework.CountShootdown);
```

```lua
local State = require("@std/framework_state")
Events.playerSpell:connect(function() State.playerBombs += 1 end)
Events.playerShootdown:connect(function() State.playerShootdowns += 1 end)
```

Without this, every spell card pays its bonus.

## Stop a hit, or make it free

`PlayerHitting`, `PlayerMissing` and `PlayerBombing` are asked *before* the thing happens. Cancel it, or change what it costs. A shield that takes one hit:

```csharp
bool shield = true;
Events.PlayerHitting.Connect(hit =>
{
    if (!shield) return;
    shield = false;
    hit.Cancel();
    Player.SetInvincibilityFrame(60);      // or a laser hits again in the next frame
});
Events.PlayerBombing.Connect(bomb => bomb.Cost = 0);   // bombs are free, even with none left
```

```lua
local shield = true
Events.playerHitting:connect(function(hit)
  if not shield then return end
  shield = false
  hit:cancel()
  player:setInvincibilityFrame(60)         -- or a laser hits again in the next frame
end)
Events.playerBombing:connect(function(bomb) bomb.cost = 0 end)   -- bombs are free, even with none left
```

**Decide in the listener itself.** After a wait it is too late. All the rules: [Stage events](../reference/stage-events.md#asked-before-it-happens).

## Read and rebind input actions

Ask for actions by name, not for keys:

```csharp
if (Actions.Focus.IsDown) player.SetColor(new Rgb(200, 200, 255));
if (Actions.Bomb.IsPressed) Console.WriteLine("bomb key");
```

```lua
local Actions = require("@std/actions")
if Actions.down("focus") then player:setColor(200, 200, 255) end
if Actions.pressed("bomb") then print("bomb key") end
```

> **Replays record actions, not the keyboard and the mouse.** Read directly, they make a replay go wrong. See
> [Determinism and replays](../concepts/determinism.md).

**To add a key for an ability of your own**, number a virtual key from `FirstPlayerKey` (in a stage, from `FirstStageKey`), bind it, and have replays
record it. At most 7 keys can be recorded, and they have to be added in the same order every time.

```csharp
VirtualKey dash = VirtualKey.FirstPlayerKey;
Input.Bind(dash, Key.C, GamepadButton.West);
Input.AddReplayTarget(dash);
bool dashing = Input.VirtualKeyState(dash) == KeyState.Push;
```

```lua
local Input = require("@std/input")
local DASH = Enums.VirtualKey.FirstPlayerKey
Input.addVirtualKey(DASH, Enums.Key.C, Enums.GamepadButton.West)
Input.addReplayTarget(DASH)
local dashing = Input.virtualKeyState(DASH) == Enums.KeyState.Push
```

**To point an action at another virtual key**, set `Actions.Focus.Key` / `Actions.keys.focus`. Which keyboard key stands for an existing action is up to
the user, in the [configuration tool](../reference/configuration-tool.md).
