---
id: DOC-055
title: "Load files without stalling"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/object-lifetime.md, ../concepts/determinism.md]
related: [../concepts/object-lifetime.md, transitions.md]
---

<!-- page: DOC-055 -->
# Load files without stalling

**Goal:** no hiccup when a boss, a tune or a model appears for the first time.

**You need** to know [what is loaded when](../concepts/object-lifetime.md) and [why replays repeat](../concepts/determinism.md).

A file that is first used in the middle of play is loaded right then, and the game stands still meanwhile. Load it earlier, in the background.

> **Load before the stage starts, never inside it.** How many frames a load takes differs from run to run. A stage that waits for one goes differently each time,
> and its replays go wrong. The right place is the package.

## Load in the background and wait

```csharp
AssetLoad boss = Texture.PreloadAsync(ScriptDirectory + "boss.png");
AssetLoad music = Sound.PreloadAsync(ScriptDirectory + "theme.ogg");
AssetLoad forest = Mesh.PreloadAsync(ScriptDirectory + "forest.glb");
yield return AssetLoad.All(boss, music, forest);
```

```lua
local Texture = require("@std/draw/texture")
local Sound = require("@std/engine/sound")
local here = script.directory()
Flow.all(
  Texture.loadAsync(here .. "boss.png"),
  Sound.preloadAsync(here .. "theme.ogg"),
  Objects.Mesh.preloadAsync(here .. "forest.glb")
)
```

The files are decoded beside the game, several at once. A model brings its textures along. To wait for one: `await boss` or `yield return boss.Done;` /
`Flow.await(boss)`.

**A load is not a task.** If the task that waits for it is stopped, the load goes on.

A stage that is started without a package has no place before it. Load in its `Initialize` / `initialize` with the calls that do not return until they are done:
`Texture.Preload(path)`, `Sound.Preload(path)`, `Mesh.Preload(path)` / `Texture.load`, `Sound.preload`, `Objects.Mesh.preload`. The game stands still, but before
anything moves.

## Show a loading screen

The game goes on while files load, so animate something:

```csharp
private async DanmakuTask LoadAll(string[] pictures)
{
    using var label = new Text { Content = "Loading ...", DrawLayer = "menu", Position = new(500, 440) };
    AssetLoad[] loads = [.. pictures.Select(path => Texture.PreloadAsync(path))];
    while (loads.Any(load => !load.IsDone))
    {
        label.Content = $"Loading {loads.Count(load => load.IsDone)} / {loads.Length}";
        await Wait.Frame;
    }
}
```

```lua
local Texture = require("@std/draw/texture")

local function loadAll(pictures: { string })
  local label = Objects.Text.new{ content = "Loading ...", drawLayer = "menu", position = Types.vec2(500, 440) }
  local loads = {}
  for i, path in pictures do loads[i] = Texture.loadAsync(path) end
  repeat
    local ready = 0
    for _, load in loads do if load:isDone() then ready += 1 end end
    label.content = `Loading {ready} / {#loads}`
    yield()
  until ready == #loads
  label:delete()
end
```

## Load the next stage behind a transition

Hold the last picture, load, then start the stage. It keeps the picture until it has something to show:

```csharp
Transition.Hold();
await AssetLoad.All(
    Texture.PreloadAsync(ScriptDirectory + "stage2/boss.png"),
    Sound.PreloadAsync(ScriptDirectory + "stage2/theme.ogg"));
StageRun next = StartStage(new Stage2(), holdWhenOver: true, transitionFade: 16);
```

```lua
local Texture = require("@std/draw/texture")
local Sound = require("@std/engine/sound")
local Transition = require("@std/ui/transition")
local Stages = require("@std/game/stages")
local here = script.directory()

Transition.hold()
Flow.all(Texture.loadAsync(here .. "stage2/boss.png"), Sound.preloadAsync(here .. "stage2/theme.ogg"))
local next = Stages.start(here .. "Stage2.lua", { holdWhenOver = true, transition = { fade = 16 } })
```

Without waiting here, the picture is let go after two frames of the new stage, whether the files are there or not. More about it in
[Fade between scenes and stages](transitions.md).

## Handle a missing file

**A file that cannot be loaded raises no error.** The load counts as done, and the log says why. Ask the load:

```csharp
AssetLoad boss = Texture.PreloadAsync(ScriptDirectory + "boss.png");
if (!await boss) Console.Error.WriteLine($"cannot load {boss.Path}");
```

```lua
local Texture = require("@std/draw/texture")
local load = Texture.loadAsync(script.directory() .. "boss.png")
if not Flow.await(load) then warn("cannot load " .. load.path) end
```

In C# projects, use the [generated names](../csharp/assets.md): a misspelled file then fails the build.

## Unload what is done with

A loaded file stays when a stage ends, so the next stage finds it ready. Sounds go when the package closes. Pictures and models stay until you let go of them:

```csharp
Texture.Unload(ScriptDirectory + "stage1/boss.png");
Sound.Unload(ScriptDirectory + "stage1/theme.wav");
Mesh.Unload(ScriptDirectory + "stage1/forest.glb");
```

```lua
require("@std/draw/texture").unload(script.directory() .. "stage1/boss.png")
require("@std/engine/sound").unload(script.directory() .. "stage1/theme.wav")
Objects.Mesh.unload(script.directory() .. "stage1/forest.glb")
```

- A sprite that still shows the picture keeps it until the sprite is deleted.
- **WAV files are kept uncompressed in memory**, about 10 MB for each minute of stereo music. Use `.ogg` or `.opus` for long pieces, or unload them.
- A picture takes 4 bytes for each pixel, whatever the size of the file: 2048 × 2048 is 16 MB.
