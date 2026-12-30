---
id: DOC-089
title: "Play music and sound effects"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/object-lifetime.md]
related: [preload-files.md]
---

<!-- page: DOC-089 -->
# Play music and sound effects

**Goal:** play effects, loop a tune at the right place, and fade it out.

**You need** to know [what belongs to a stage and what to the package](../concepts/object-lifetime.md).

`.wav`, `.ogg`, `.mp3`, `.flac` and `.opus` files can be played.

## Play a sound effect

```csharp
Sound.PlaySe(ScriptDirectory + "shot.wav");
```

```lua
local Sound = require("@std/engine/sound")
Sound.playSe(script.directory() .. "shot.wav")
```

The same file can play several times at once. **A missing file raises no error**: the call returns false, and the log says why.

The first use reads the file from the disk. Load effects that must come at the right moment before: `Sound.Preload(path)` / `Sound.preload(path)`, or in
the background ([Load files without stalling](preload-files.md)).

## Loop music between two points

Most tunes have an opening that should play only once. Give the start and the end of the part that repeats, in seconds:

```csharp
Sound.PlayBgm(ScriptDirectory + "stage.ogg", loopStart: 12.5f, loopEnd: 97f);
Sound.Stop(ScriptDirectory + "stage.ogg", fadeMs: 2000);      // later: fade out over two seconds
```

```lua
local Sound = require("@std/engine/sound")
Sound.playBgm(script.directory() .. "stage.ogg", 12.5, 97)
Sound.stop(script.directory() .. "stage.ogg", 2000)           -- later: fade out over two seconds
```

An end of 0 is the end of the file. Without either, the whole file repeats.

If you hear a click at the loop, the two points do not fit. Give them in samples with a sound object: `SetLoopSamples(start, end)` / `setLoopSamples`.

## Control one sound

Make an object to pause, move or fade a sound. It is silent until you play it:

```csharp
if (Sound.Create(ScriptDirectory + "stage.ogg", SoundDivision.Bgm) is { } music)
{
    music.Loop = true;
    music.SetLoopTime(12.5f, 97f);
    music.Volume = 0.8f;          // 0 to 1
    music.Pan = -0.2f;            // -1 is left, 1 is right
    music.Play();
    await Wait.Frames(600);
    music.Fade(-0.5f);            // half of the full volume less each second
    await Wait.Frames(120);
    music.Dispose();
}
```

```lua
local Sound = require("@std/engine/sound")
local music = Sound.create(script.directory() .. "stage.ogg", Sound.Division.Bgm)
if music then
  music.loop = true
  music:setLoopTime(12.5, 97)
  music.volume = 0.8              -- 0 to 1
  music.pan = -0.2                -- -1 is left, 1 is right
  music:play()
  task.wait(600)
  music:fade(-0.5)                -- half of the full volume less each second
  task.wait(120)
  music:delete()
end
```

> **Volume goes from 0 to 1 and pan from -1 to 1.** The original engine counted to 100; divide the numbers of a ported script.

- Set the loop before `Play`: a new one counts from the next `Play` on.
- `Pause()` keeps the place, `Stop()` goes back to the start.
- `Pitch` changes the speed and the tone together.
- `Create` returns null / nil if the file cannot be loaded.

## Set volume by division

Every sound belongs to a division: music, effects or voices. Each has a volume of its own on top of the sound's. Use it for a volume setting:

```csharp
Sound.SetDivisionVolume(SoundDivision.Bgm, 0.5f);
Sound.SetDivisionVolume(SoundDivision.Se, 0.8f);
```

```lua
local Sound = require("@std/engine/sound")
Sound.setDivisionVolume(Sound.Division.Bgm, 0.5)
Sound.setDivisionVolume(Sound.Division.Se, 0.8)
```

`PlayBgm` uses the music division and `PlaySe` that of the effects. For a sound object, give the division when you create it; effects are the default. The engine
does not keep these volumes for the next start: [save them](save-data.md) yourself.

## Keep music across stages

**A sound ends with whoever started it.** What a stage starts stops when that stage is torn down. What the package starts goes on, through all its stages.

So start music that should not stop in the package:

```csharp
Sound.PlayBgm(ScriptDirectory + "theme.ogg");
await StartStage(new Stage1());
await StartStage(new Stage2());                  // the tune plays on
Sound.Stop(ScriptDirectory + "theme.ogg", fadeMs: 1000);
```

```lua
local Sound = require("@std/engine/sound")
local Stages = require("@std/game/stages")
local here = script.directory()
Sound.playBgm(here .. "theme.ogg")
Stages.play(here .. "Stage1.lua")
Stages.play(here .. "Stage2.lua")                -- the tune plays on
Sound.stop(here .. "theme.ogg", 1000)
```

A stage can stop the package's tune by its path, for a boss theme of its own. Loaded files stay in memory in both cases; see
[Unload what is done with](preload-files.md#unload-what-is-done-with).
