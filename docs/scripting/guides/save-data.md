---
id: DOC-056
title: "Save scores, settings and files"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/script-trust.md]
related: [../concepts/script-trust.md, ../reference/th-dnh-def.md]
---

<!-- page: DOC-056 -->
# Save scores, settings and files

**Goal:** keep a high score, a setting or an unlocked stage until the next time the game is played.

**You need** to know [which files a script may use](../concepts/script-trust.md).

**Common data** is a set of named values that every script of the game sees. It is grouped in **areas**, and an area can be saved to a file.

## Keep a value in an area

```csharp
var score = CommonData.Areas["score"];
score.Set("best", 120000L);
long best = score.Get("best", 0L);           // the second value is what you get if the key is missing
```

```lua
local CommonData = require("@std/engine/commondata")
local score = CommonData.area("score")
score:set("best", 120000)
local best = score:get("best", 0)            -- the second value is what you get if the key is missing
```

- A value is a number, a truth value, a string, or a list of those. What is stored is a copy.
- A package and its stages see the same areas, so this is also how they hand values to each other.
- **The data is cleared when another game starts.** What should last has to be saved.
- For [replays](#store-data-in-a-replay), a stage must not depend on data that differs the next time.

## Save and load an area

Load once at the start, save when something changed:

```csharp
var score = CommonData.Areas["score"];
score.Load();                                // false if there is no file yet; the area is left as it was
if (Stage.Score > score.Get("best", 0L))
{
    score.Set("best", Stage.Score);
    try { score.Save(); }
    catch (IOException error) { Console.Error.WriteLine(error.Message); }
}
```

```lua
local CommonData = require("@std/engine/commondata")
local score = CommonData.area("score")
score:load()                                 -- false if there is no file yet; the area is left as it was
if Stage.getScore() > (score:get("best", 0) :: number) then
  score:set("best", Stage.getScore())
  local ok, why = score:save()
  if not ok then warn(why) end
end
```

> **In C#, `Save` throws an `IOException` if it cannot write**, for example on a full or protected disk. In Luau it returns `false` and the reason. `Load` never
> throws for a missing or damaged file.

**C# and Luau write different formats.** Neither can read the other's files, nor those of the original engine. If you port your game from one language to the
other, old saves are lost.

## Declare typed areas in C#

Keys as strings are easy to misspell. Declare them as properties instead, and the build writes the rest:

```csharp
[CommonDataArea("score")]
public static partial class ScoreData
{
    [CommonDataKey("best")] public static partial long Best { get; set; }
    [System.ComponentModel.DefaultValue(3)] public static partial int Lives { get; set; }    // 3 while the key is missing
    public static partial List<string> SpellsGot { get; set; }                               // an empty list while missing
    public static partial int? LastStage { get; set; }                                       // null while missing; null removes it
}
```

```text
ScoreData.Area.Load();
ScoreData.Best = Math.Max(ScoreData.Best, Stage.Score);
ScoreData.Area.Save();
```

- Without `[CommonDataKey]`, the key has the property's name.
- The class and the properties have to be `static` and `partial`. The build says what is wrong ([Build checks](../csharp/build-checks.md)).
- **A list you get is a copy.** To add to it, change it and set it: `var got = ScoreData.SpellsGot; got.Add("Moon"); ScoreData.SpellsGot = got;`

## Name the save folder

```text
 the game folder/
   script/
     MyGame/
       MyGame.dll  or  Main.lua     <- the script you started
   data/
     MyGame/                        <- named after that folder
       score.dat                    <- the area "score"
       config.dat                   <- the area "config"
```

The stages of a package save where the package does. To use another name, set it before you load or save anything:

```csharp
CommonData.SaveName = "MyGame2";
```

```lua
local CommonData = require("@std/engine/commondata")
CommonData.saveName = "MyGame2"
```

Pick a name that no other game has. If two games share it, they overwrite each other's files.

Files of older engine versions, `data/<name>_common_<area>.dat`, are still read while there is no new one.

## Store data in a replay

A replay repeats the keys, not your data. If a stage looks at common data, such as a chosen difficulty, there are two ways to have it right in the replay.

**From the package**, name the areas when you start the stage. The recording keeps them as they were, and puts them back before it plays:

```csharp
StageRun run = StartStage(new Stage1(), new StageReplay(), carryAreas: ["run"]);
```

```lua
local Stages = require("@std/game/stages")
local Replay = require("@std/engine/replayfiles")
local run = Stages.start(script.directory() .. "Stage1.lua", { replay = Replay.newStage(), carryAreas = { "run" } })
```

**From the stage itself**, store an area while recording and read it back in the replay:

```csharp
var options = CommonData.Areas["options"];
if (!options.LoadFromReplay()) options.SaveToReplay();     // reads only in a replay, writes only while recording
```

```lua
local CommonData = require("@std/engine/commondata")
local options = CommonData.area("options")
if Stage.isReplay() then options:loadFromReplay() else options:saveToReplay() end
```

While a replay plays, a Luau script cannot write any file, common data included. A C# script can. So save scores in the package,
and only when `run.IsReplay` is false, or watching a replay changes the high score.

## Read and write other files in Luau

Luau scripts have `fs` and `io`. What they may do is set for the whole game in [`th_dnh.def`](../reference/th-dnh-def.md). By default they may read the game
folder, and write only to `data/` through common data.

```lua
local text, why = fs.read(script.directory() .. "dialogue.txt")
if not text then warn(why) end

local ok, reason = fs.write("script/MyGame/notes.txt", "hello")     -- needs fileAccess = "game"
if not ok then warn(reason) end
```

- They return `nil` and a message when something fails; they raise no error.
- They do not see files inside an [archive](../shipping/archives.md).
- `@std/engine/path` joins and splits paths and lists folders.

A C# script uses .NET's `File` and `Path`. Nothing limits it, so take care what you write, and keep to your own folder.
