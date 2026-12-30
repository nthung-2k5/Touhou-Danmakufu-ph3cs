---
id: DOC-042
title: "Write a boss fight"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/scenes-and-packages.md, tasks.md]
related: [../reference/stage-events.md, hit-areas.md, move-and-tween.md]
---

<!-- page: DOC-042 -->
# Write a boss fight

**Goal:** a boss with an attack and a spell card, with life bar, timer and capture bonus.

**You need** to know what [scenes and script kinds](../concepts/scenes-and-packages.md) are, and how to [run tasks](tasks.md).

```text
 frame   | Initialize ... shots, moves ... | life 0 or time up | bosses deleted | next step
         |                                 |                   |                |
 step 1  [==== attack ====================]| (OnTimeout)       | OnStepEnded    |
 step 2                                                                         [ Initialize, OnSpellStarted ==== spell ====]
                                                                                       life 0 in time: OnSpellGained(bonus)
```

## Declare a step

A step is one attack. The scene makes the boss, asks the step for its values and runs it.

1. State the life and the time limit in seconds.
2. In `Initialize` / `initialize`, start the tasks that belong to the boss.
3. In the main loop, wait until the boss is down.
4. **Delete the boss and close the script.** The fight goes on to the next step only once the boss is deleted. Ten seconds after it is down the
   scene deletes it itself and warns in the log, so that a script that failed does not stop the fight.

C#:

```csharp
[Script(ScriptType.Single, Title = "First attack")]
public sealed class FirstAttack : BossStep
{
    public override double Life => 1500;
    public override double TimerSeconds => 60;

    public override void Initialize() => AddTask(Work(), owner: Boss);

    public override IEnumerable<Yield> MainLoop()
    {
        yield return Boss.Defeated;     // by shots, or because the time ran out
        Shot.DeleteInCircle(ShotDeleteType.All, ShotDeleteEffect.ConvertToItem, ShotOwner.Enemy, 0, 0);
        Boss.Delete();
        CloseScript();
    }

    private IEnumerable<Yield> Work()
    {
        yield return Boss.MoveTo(192, 80, 60);
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));   // from now on she can be hit
        while (true)
        {
            Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, Motion.Linear(speed: 2, angle: Stage.Rand(0, 360)), Shape.Ring(24));
            yield return Wait.Frames(20);
        }
    }
}
```

Luau, in `FirstAttack.lua`:

```lua
--@kind single
--@title First attack

local BossStep = require("@std/game/bossscene").BossStep
local Collider = require("@std/game/collider")
local DS = require("@std/bullets/ds")
local Enums = require("@std/core/enums")
local Flow = require("@std/core/flow")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")

local FirstAttack = BossStep.define({ life = 1500, timer = 60 })

function FirstAttack:initialize()
  self.boss:spawn(self.work, self)
end

function FirstAttack:mainLoop()
  Flow.await(self.boss.defeated)     -- by shots, or because the time ran out
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
  self.boss:delete()
  script.close()
end

function FirstAttack:work()
  local boss = self.boss
  Flow.await(boss:moveTo(192, 80, 60))
  boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }   -- from now on she can be hit
  while true do
    Shot.fire(boss.x, boss.y, {
      style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 2, angle = Stage.rand(0, 360) },
    })
    task.wait(20)
  end
end

return FirstAttack
```

A boss has **no hit areas and no picture** until you give them. See [Set hit areas](hit-areas.md) and
[Animate an enemy or the player](sprites.md#animate-an-enemy-or-the-player).

For several bosses at once, override `Lives` / set `lives` with one number for each. They are in `Bosses` / `self.bosses`. The step ends when all of them
are down, or with `RequireAllDown => false` / `requireAllDown = false` when one is.

## Make it a spell card

Say that it is one, and give the bonus:

```csharp
public sealed class SecondSpell : BossStep
{
    public override double Life => 300;
    public override double TimerSeconds => 40;
    public override bool IsSpell => true;
    public override long SpellScore => 100000;

    public override IEnumerable<Yield> MainLoop()
    {
        yield return Boss.Defeated;
        Boss.Delete();
        CloseScript();
    }
}
```

```lua
local BossStep = require("@std/game/bossscene").BossStep
local SecondSpell = BossStep.define({ spell = true, life = 300, timer = 40, bonus = 100000 })
```

- **The bonus shrinks with the clock.** Half the time left gives half of it. A durable spell (`IsDurable` / `durable = true`) keeps it whole, and can be
  captured by lasting until the timer runs out.
- Without a time limit the bonus stays whole.
- To change the time that is left, call `Scene.SetTimer(frames)` / `self.scene:setTimer(frames)`.
- To begin the spell only once the boss is in place, leave `IsSpell` out and call `StartSpell()` / `self:startSpell()` then.
- A last spell (`IsLastSpell` / `lastSpell = true`) ends when the player goes down. That still costs a life, unless the step says otherwise in its
  `Initialize` / `initialize`. The player goes down and comes back as always:

    ```csharp
    Events.PlayerMissing.Connect(miss => miss.LifeCost = 0, owner: Boss);
    ```

    ```lua
    Events.playerMissing:connect(function(miss) miss.cost = 0 end, self.boss)
    ```

## Change what a capture is, and its bonus

The step itself says whether it was captured, and what its bonus is worth now. The score, the text on the screen and the
[results](#read-the-results) go by its answer. Here bombs are allowed, and the bonus stays whole for the first 5 seconds:

```csharp
public sealed class Lenient : BossStep
{
    public override bool IsSpell => true;
    public override double TimerSeconds => 40;
    public override long SpellScore => 100000;

    public override bool IsCaptured => !Scene.IsTimedOut && Scene.ShootdownCount == 0;

    public override long CurrentBonus =>
        Scene.OriginalTimerFrames - Scene.TimerFrames < 300 ? SpellScore : base.CurrentBonus;

    public override IEnumerable<Yield> MainLoop() { yield return Boss.Defeated; Boss.Delete(); }
}
```

```lua
local BossStep = require("@std/game/bossscene").BossStep
local Lenient = BossStep.define({ spell = true, timer = 40, bonus = 100000 })

function Lenient:isCaptured()
  return not self.scene:isTimedOut() and self.scene:shootdownCount() == 0
end

function Lenient:currentBonus()
  local passed = self.scene:originalTimerFrames() - self.scene:timerFrames()
  if passed < 300 then return self.spellScore end
  return BossStep.currentBonus(self)
end
```

- `IsCaptured` / `isCaptured` is asked once, when the bosses are down, and only of a spell card.
- To share the rules between spell cards, put them in a base step that the others derive from (`BossStep.define(Lenient, { ... })`).
- The templates' magic circle draws a thinner ring after a bomb or a miss. If your rules differ, change its `miss` line in your copy.

## Give a step its own clock

Every frame the scene hands the step the frames it has left, and the step returns how many are left after this one. This clock stands still
while the player is down, and runs at half speed while they focus:

```csharp
public sealed class SlowClock : BossStep
{
    public override bool IsSpell => true;
    public override double TimerSeconds => 40;

    public override double NextTimer(double frames)
    {
        if (Player.Current is { State: PlayerState.Down }) return frames;
        return frames - (Actions.Focus.IsDown ? 0.5 : 1);
    }

    public override IEnumerable<Yield> MainLoop() { yield return Boss.Defeated; Boss.Delete(); }
}
```

```lua
local Actions = require("@std/engine/actions")
local BossStep = require("@std/game/bossscene").BossStep
local Enums = require("@std/core/enums")
local Player = require("@std/game/player")
local SlowClock = BossStep.define({ spell = true, timer = 40 })

function SlowClock:nextTimer(frames)
  if Player.current().state == Enums.PlayerState.Down then return frames end
  return frames - (if Actions.down("focus") then 0.5 else 1)
end
```

- **At 0 the time is up**, as with the usual clock. The bonus and the display follow this clock too.
- It is asked only while there is time left, so not in a step without a time limit.
- The time on the screen is whole seconds, up to 99. To show it another way, draw it in a HUD of your own from `Scene.TimerFrames` /
  `self.scene:timerFrames()`.
- To end a step by something other than time, such as 50 grazes, set the boss's life to 0 yourself. That counts as beating it.

## Play steps in order or together

A `Single` / `single` script can be played by itself from the script list. To play several in a row, write a plural script:

```csharp
[Script(ScriptType.Plural, Title = "The whole fight")]
public sealed class WholeFight : Scene<IReadOnlyList<StepResult>>
{
    protected override DanmakuTask<IReadOnlyList<StepResult>> Play() => BossScene.Fight(new Opening(), new Finale());
}
```

```text
--@kind plural
--@title The whole fight

local BossScene = require("@std/game/bossscene").BossScene
local FirstAttack = require("./FirstAttack")
local SecondSpell = require("./SecondSpell")

return {
  mainLoop = function() BossScene.fight { FirstAttack.new(), SecondSpell.new() } end,
}
```

The next boss appears where the last one was.

**To show several steps on one life bar**, put them in one group. Steps with the same group number share the bar, divided by their life:

```csharp
var scene = new BossScene();
scene.Add(0, new Opening());        // these two share a life bar
scene.Add(0, new Finale());
scene.Add(1, new Opening());        // then this one
AddTask(scene.Run());
```

```lua
local Bosses = require("@std/game/bossscene")
local Opening = Bosses.BossStep.define({ life = 500 })
local Finale = Bosses.BossStep.define({ life = 1000, spell = true })

local scene = Bosses.BossScene.new()
scene:add(0, Opening.new())         -- these two share a life bar
scene:add(0, Finale.new())
scene:add(1, Opening.new())         -- then this one
task.spawn(scene.run, scene)
```

Steps in a group still play one after the other. For two attacks at the same moment, start two tasks in one step.

## Move the boss

- To a point: `yield return Boss.MoveTo(192, 80, 60);` / `Flow.await(boss:moveTo(192, 80, 60))`.
- Without waiting: `_ = Boss.MoveTo(192, 80, 60);` / `boss:moveTo(192, 80, 60)`.
- Along a path: [Follow a motion](move-and-tween.md#follow-a-motion).

Pick random places with `Stage.Rand` / `Stage.rand`, so that a replay picks the same ones.

## React to timeout, capture and end

In C#, override the step's methods:

```csharp
public sealed class Talkative : BossStep
{
    public override bool IsSpell => true;
    public override double TimerSeconds => 30;

    public override void OnSpellStarted() => Sound.PlaySe(ScriptDirectory + "spell.wav");
    public override void OnTimeout() => Console.WriteLine("time up");
    public override void OnSpellGained(long bonus) => Console.WriteLine($"captured: {bonus}");
    public override void OnStepEnded() => Console.WriteLine("over");

    public override IEnumerable<Yield> MainLoop() { yield return Boss.Defeated; Boss.Delete(); }
}
```

In Luau, or in C# from outside the step, listen to the scene:

```lua
local BossStep = require("@std/game/bossscene").BossStep
local Talkative = BossStep.define({ spell = true, timer = 30 })

function Talkative:initialize()
  self.scene:connect("spellStarted", function() print("spell") end)
  self.scene:connect("timeout", function() print("time up") end)
  self.scene:connect("spellGained", function(bonus) print("captured", bonus) end)
  self.scene:connect("stepEnded", function() print("over") end)
end
```

```csharp
BossScene scene = BossScene.Current!;
scene.SpellGained += amount => Console.WriteLine($"captured: {amount}");
```

The end of a step is not reported if the whole stage is stopped in the middle of it.

## Draw a magic circle

The engine draws no circle around a spell card's boss. The templates bring one as a file of your own: `MagicCircle.cs` (template kind `plural`) and
`template/MagicCircle.lua`.

1. Copy the file beside your script.
2. Start it in the step's `Initialize` / `initialize`.
3. Wait for it before you close the script, or its last animation is cut off.

```text
// C#
_circle = AddTask(MagicCircle.Run(Scene));
...
yield return Wait.Until(() => _circle.IsDone);
CloseScript();

-- Luau
self.circle = task.spawn(MagicCircle.run, self.scene)
...
Flow.await(self.circle)
script.close()
```

It is yours: change its picture or colours, or leave it out.

## Read the results

`Fight` / `fight` returns one result for each step, in order:

```csharp
IReadOnlyList<StepResult> results = await BossScene.Fight(new Opening());
if (results.All(step => !step.Spell || step.Captured)) Stage.AddScore(1000000);   // every spell card captured
```

```lua
local Bosses = require("@std/game/bossscene")
local Opening = Bosses.BossStep.define({ life = 500, spell = true, bonus = 1000 })

local all = true
for _, result in Bosses.BossScene.fight { Opening.new() } do
  if result.spell and not result.captured then all = false end
end
if all then Stage.addScore(1000000) end   -- every spell card captured
```

In a stage, run the plural script as a scene and wait for it: `await PlayScene(new WholeFight())` / `Scene.play(BossScene.fight, steps)`.
