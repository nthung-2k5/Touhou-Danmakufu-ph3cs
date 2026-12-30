# @std/engine/replayfiles

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/replayfiles")`

Replays as objects: what one stage recorded (a stage replay), and a saved or to-be-saved replay of a whole run (a replay file: who
played, when, and the stages). The engine holds the data; these are handles to it. Release what you no longer need; a stage replay
must outlive the stage that records into it.

```lua
local recording = Replay.newStage()
Flow.await(Stages.start("script/MyGame/stage1.lua", { replay = recording }))
local file = Replay.newFile("Me")
file:addStage(recording)
if file:canSave() then file:save("MyGame", 1, "ANON") end
```

Errors: save returns nil and a message when it cannot write; Replay.load returns nil for a slot that is empty or cannot be read.

## Functions

- `Replay.newStage(): StageReplay` - An empty stage replay, to start a stage with so that it records.
- `Replay.newFile(playerName: string): ReplayFile` - An empty replay file played by `playerName`, dated now.
- `Replay.load(store: string, slot: number): ReplayFile?` - The replay file in a slot of a store, or nil.
- `Replay.list(store: string): { ReplayFile }` - Every replay file of a store, by slot.
- `Replay.fromLastRun(): ReplayFile?` - The stage that ran last as a replay file (what the engine's end screen offers to save), or nil if it recorded nothing.
- `Replay.slots(store: string): { ReplayInfo | boolean }` - The 99 slots of a store: false for an empty one, else its info.

## Type `StageReplay`

One stage's seed, keys and score. Empty (from newStage) it records when a stage is started with it.

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `score` | `(self: StageReplay) -> number` |  |
| `release` | `(self: StageReplay) -> ()` |  |

## Type `ReplayInfo`

| field | type | |
| --- | --- | --- |
| `index` | `number` |  |
| `userName` | `string` |  |
| `playerName` | `string` |  |
| `date` | `string` |  |
| `totalScore` | `number` |  |
| `stageCount` | `number` |  |

## Type `ReplayFile`

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `info` | `(self: ReplayFile) -> ReplayInfo` |  |
| `checkPrograms` | `(self: ReplayFile) -> string?` | nil if the replay can be played back, else why not: a bullet program file it was recorded with has changed since (it would drift). A stage started with it checks this too. |
| `stage` | `(self: ReplayFile, n: number) -> StageReplay?` | A copy of the file's n-th stage (from 1) to play back, or nil if it has no such stage. |
| `addStage` | `(self: ReplayFile, stage: StageReplay) -> ()` | A copy of a stage replay joins the file's stages, and the score made in it (without what was carried in) the file's total. |
| `save` | `(self: ReplayFile, store: string, slot: number, userName: string) -> (boolean?, string?)` | Files the replay in a slot as played by `userName`. true, or nil and why (a file holding a continued stage is refused). |
| `canSave` | `(self: ReplayFile) -> boolean` | False when a stage of it was continued (StageRun:continue): its keys stop at the game over, so it would not play back, and save refuses it. |
| `setUserData` | `(self: ReplayFile, key: string, value: number \| boolean \| string \| { any }) -> ()` | SetReplayUserData: keeps a value with the file (saved with it; numbers, booleans, strings and lists of those). Set them before save. |
| `getUserData` | `(self: ReplayFile, key: string, default: any?) -> any?` | GetReplayUserData: the value, or `default` (nil if none). |
| `hasUserData` | `(self: ReplayFile, key: string) -> boolean` | IsReplayUserDataExists |
| `release` | `(self: ReplayFile) -> ()` |  |
