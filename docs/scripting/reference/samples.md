---
id: DOC-069
title: "Sample scripts"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../csharp/getting-started.md, ../luau/getting-started.md]
---

<!-- page: DOC-069 -->
# Sample scripts

What comes with the engine to read and copy.

<!-- TODO(visual): a thumbnail for each sample. -->

## Luau samples by topic

**The ph3sx samples exist in Luau only.** They are in `script/sample/`, one file each, and share a boss in `SampleBoss.lua`. A `.glsl` file beside a sample is its shader.

| Topic | File | What it shows |
| --- | --- | --- |
| Firing | `SampleA01.lua` | one shot straight down |
| | `SampleA02.lua` | five shots aimed at the player |
| | `SampleA03.lua` | shots that turn to the player after a while |
| Pattern shots | `SampleB01.lua` | the patterns of `PatternShot` |
| | `SampleB02.lua`, `SampleB03.lua` | transforms |
| | `SampleB04.lua` | transforms with lasers |
| Render to texture | `SampleE01.lua` | motion blur |
| | `SampleE02.lua` | a wavering area around the boss |
| Pictures | `SampleRB01.lua` | part of a picture |
| | `SampleRB02.lua` | turning and scaling it |
| | `SampleRB03.lua` | many of them in one sprite list |
| Particle lists | `SampleRC01.lua` | many copies of one picture |
| | `SampleRC02.lua` | the same with a shader |
| | `SampleRC03.lua` | in the 3D scene |
| Pixel shaders | `SamplePS01.lua` | the playfield in one colour |
| | `SamplePS02.lua` | a mask |
| | `SamplePS03.lua` | a wavering area around the boss |
| Vertex shaders | `SampleVS01.lua` | moving vertices |
| | `SampleVS02.lua` | distortion |
| | `SampleVS03.lua` | in the 3D scene |

| Larger scripts | What it is |
| --- | --- |
| `script/hello/HelloSprite.lua` | the smallest script that draws something |
| `script/ExRumia/` | a boss fight, a stage, and a package with title, pause, replay and end screens |
| `script/player/default_player/` | the default player |

## C# scripts in the repository

They are source projects, under `extras/dotnet/examples/`.

| Folder | What it is |
| --- | --- |
| `extras/dotnet/examples/HelloSprite` | the smallest script |
| `extras/dotnet/examples/ExRumia` | the ExRumia fight, stage and package |
| `extras/dotnet/examples/DefaultPlayer` | the default player |

The build puts the DLLs into `script/` of the engine's folder, if it was built with C#.

## Starter templates

| Language | Template | Makes |
| --- | --- | --- |
| Luau | `template/MyAttack.lua` | a boss attack |
| | `template/MySpell.lua` with `template/MagicCircle.lua` | a spell card |
| | `template/MyStage.lua` | a stage |
| | `template/MyPackage.lua` with `template/MyStage.lua` | a package: title, one stage, end screen |
| C# | `dotnet new danmakufu-script --kind <kind>` | see [Template options](../csharp/project-settings.md#template-options) |
