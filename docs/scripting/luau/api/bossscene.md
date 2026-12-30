# @std/game/bossscene

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/bossscene")`

ObjEnemyBossScene and the boss steps it plays.

A BossStep is one step of a boss fight - what the old language called a Single script run inside the scene: a non-spell attack, a
spell card ... The scene asks it for its life, timer and spell data (plain fields), makes the boss Enemy objects for it, then runs
its initialize and mainLoop like any script, with tasks of their own. The step ends when its boss(es) are down and the script has
deleted them; the scene then moves on.

```lua
local BossStep = require("@std/game/bossscene").BossStep
local Attack = Class.define(BossStep)
Attack.life = 1500
Attack.timerSeconds = 60
function Attack:initialize() ... self.boss ... end
```

## Functions

- `BossStep.new(): BossStep`
- `BossStep.define(base: any, data: StepData): any` or `BossStep.define(data: StepData): any` - A step declared as data: a class built on `base` (BossStep when left out) with those values, and a new() that makes one.

    ```lua
    local MidnightReverie = BossStep.define(ExRumiaStep, { title = "Midnight Reverie", life = 300, timer = 60, bonus = 30000 })
    ```

- `BossScene.new(): BossScene`
- `BossScene.fight(steps: { BossStep }): { StepResult }` - Plays a boss fight of `steps`, one after the other, in the running task (as a scene: Scene.play(BossScene.fight, steps)), and returns how each step ended, in order.

## Type `BossStep`

What a step is: set these as fields of the step's class (or in new/initialize), and define initialize and mainLoop.

| field | type | |
| --- | --- | --- |
| `title` | `string?` | The spell card's name, for the HUD and the spell history (nil: none). |
| `life` | `number` | The life of the boss. |
| `lives` | `{ number }?` | The life of each boss when the step has several (one entry each); {life} when nil. |
| `timerSeconds` | `number` | Time limit in seconds (0 = none); when it runs out the boss life is set to 0. |
| `isSpell` | `boolean` |  |
| `spellScore` | `number` | The bonus for capturing the spell card. |
| `isLastSpell` | `boolean` |  |
| `isDurable` | `boolean` | A durable spell keeps its full bonus no matter how long it took. |
| `requireAllDown` | `boolean` | true: every boss must be down to end the step; false: one is enough. |
| `scriptDirectory` | `string?` | The folder script.directory() gives inside the step; the scene's own when nil. |
| `boss` | `Enemy.Enemy` | The first boss, made by the scene before initialize runs. |
| `startSpell` | `(self: BossStep) -> ()` | This step is now a spell card (the HUD announces it, the bonus rules apply). |
| `isCaptured` | `(self: BossStep) -> boolean` | Whether the spell card counts as captured, asked when its bosses are down. Define your own for other rules; as it is: in time (a durable spell may time out), with no bomb and no miss. |
| `currentBonus` | `(self: BossStep) -> number` | The bonus the spell is worth right now. Define your own for other rules; as it is: spellScore, shrinking with the clock unless the spell is durable or has no time limit. |
| `nextTimer` | `(self: BossStep, frames: number) -> number` | The step's clock: given the frames that are left, returns how many are left after this frame (fractions count; at 0 the time is up). Asked every frame while there is time left. Define your own to pause it, or to run it at another speed. |
| `initialize` | `((self: BossStep) -> ())?` |  |
| `mainLoop` | `((self: BossStep) -> ())?` |  |
| `[string]` | `any` |  |

## Type `BossScene`

A boss fight: groups of steps played one after the other.

| field | type | |
| --- | --- | --- |
| `add` | `(self: BossScene, group: number, step: BossStep) -> ()` | Adds a step to group `group` (0-based). The steps of a group are played one after the other, then the next group. |
| `connect` | `(self: BossScene, event: string, fn: (...any) -> ()) -> ()` | fn is called when: "spellStarted" a spell card begins; "timeout" the timer ran out (the bosses' life has just been set to 0); "spellGained" a spell card was captured (the argument is the bonus); "stepEnded" the active step ended and the next one is about to start. |
| `disconnect` | `(self: BossScene, event: string, fn: (...any) -> ()) -> ()` |  |
| `isActive` | `(self: BossScene) -> boolean` |  |
| `isSpell` | `(self: BossScene) -> boolean` |  |
| `isTimedOut` | `(self: BossScene) -> boolean` | Whether the active step's time is up. Never true for a step without a time limit. |
| `shootdownCount` | `(self: BossScene) -> number` | How often the player was shot down, and bombed, during the active step. |
| `bombCount` | `(self: BossScene) -> number` |  |
| `timerFrames` | `(self: BossScene) -> number` | What is left of the active step's time, and what it began with, in frames (0: no time limit). |
| `originalTimerFrames` | `(self: BossScene) -> number` |  |
| `spellScore` | `(self: BossScene) -> number` | The bonus the spell is worth right now (the step's currentBonus), in whole points. |
| `setTimer` | `(self: BossScene, frames: number) -> ()` | Sets what is left of the active step's time, in frames (ObjEnemyBossScene_SetSpellTimer). |
| `run` | `(self: BossScene) -> ()` | Runs the whole fight; ends once every step has been played and all their tasks have finished. Run it as a task. |
| `[string]` | `any` |  |

## Type `StepData`

A step's values, by the names BossStep.define takes them under (`timer` is in seconds).

| field | type | |
| --- | --- | --- |
| `title` | `string?` |  |
| `life` | `number?` |  |
| `lives` | `{ number }?` |  |
| `timer` | `number?` |  |
| `spell` | `boolean?` |  |
| `bonus` | `number?` |  |
| `lastSpell` | `boolean?` |  |
| `durable` | `boolean?` |  |
| `requireAllDown` | `boolean?` |  |
| `directory` | `string?` |  |

## Type `StepResult`

How a step of a fight ended (BossScene.fight returns one per step).

| field | type | |
| --- | --- | --- |
| `step` | `BossStep` |  |
| `spell` | `boolean` | Was it a spell card? |
| `captured` | `boolean` | Was the spell card captured? |
| `bonus` | `number` | What capturing it added to the score (0 when not captured). |
