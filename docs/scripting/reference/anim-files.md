---
id: DOC-023
title: "The .anim file format"
type: reference
track: none
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../guides/sprites.md]
---

<!-- page: DOC-023 -->
# The .anim file format

A text file of frames, clips and rules that picks the picture of an enemy or the player. Attaching one is in
[Show and animate sprites](../guides/sprites.md#animate-an-enemy-or-the-player).

## Example

```text
# ExRumia.anim
texture ExRumia.png                     # relative to this file
frame calm    1 1 64 64                 # left top right bottom, in texture pixels
frame stand   64 1 127 64
frame left    128 1 191 64
frame right   192 1 255 64
clip  stand   stand                     # a clip: its frames in order
clip  calm    calm
clip  left    left
clip  right   right
when speed == 0 and spell and not concentrate -> calm    # the first rule that holds picks the clip
when speed == 0 -> stand
when vx > 0 -> right
when vx < 0 -> left
```

```text
ExRumia.png
 x: 1        64        128       192       255
 y 1 +--------+---------+---------+---------+
     |  calm  |  stand  |  left   |  right  |
  64 +--------+---------+---------+---------+
```

One entry a line. `#` starts a comment. Words are separated by spaces or tabs, so names and file names cannot hold a space.

## texture, frame, clip

| Entry | Form | Rules |
| --- | --- | --- |
| `texture` | `texture <file>` | relative to the `.anim` file. Optional: without it the sprite keeps the texture it has |
| `frame` | `frame <name> <left> <top> <right> <bottom>` | whole numbers, in texture pixels |
| `clip` | `clip <name> <frame>... [rate <n>] [once]` | the frames must come before it in the file. `rate`: how many game frames each is shown, at least 1, 1 if left out. `once`: stops on the last frame; otherwise the clip loops |

At least one clip is required. A clip that is picked starts from its first frame, and the sprite is centred on each frame.

## when rules

`when <condition> [and <condition>]... -> <clip>`

| Condition | Holds when |
| --- | --- |
| `name op number` | the comparison does; `op` is `==`, `!=`, `<`, `>`, `<=` or `>=` |
| `name` | the value is not 0 |
| `not name` | the value is 0 |

- Rules are tried from the top. The first that holds picks the clip.
- If none holds, the clip stays as it is. Before any has held it is the first clip of the file.
- A rule may name a clip that comes later in the file.

## Values the stage supplies

| Name | Value |
| --- | --- |
| `speed` | pixels per frame |
| `angle` | the heading, in degrees |
| `vx`, `vy` | the movement along each axis, in pixels per frame |
| `key.left`, `key.right`, `key.up`, `key.down`, `key.shot`, `key.bomb`, `key.focus` | 1 while the key is pressed or held, otherwise 0. They follow a replay's keys |

Any other name is a value the script sets, 0 until it does:

| | C# | Luau |
| --- | --- | --- |
| set a value | `Boss.Anim.Set("concentrate", true)`, `Boss.Anim["phase"] = 2` | `boss.anim.concentrate = true`, `boss.anim.phase = 2` |
| which clip shows | `Boss.Anim.IsPlaying("left")` | `boss.anim:isPlaying("left")` |

The frame is picked once a frame, after everything has moved. **Animation only changes what is drawn**: hit areas and replays do not depend on it.

## Errors

**A malformed file is refused.** The log names the line, and the call that attaches the file returns `false`. In a C# project the build
reports the same as [DMK1001](../csharp/build-checks.md#asset-diagnostics).

| Message | Cause |
| --- | --- |
| `texture takes one file name` | a space in the file name, or none given |
| `frame takes a name and four numbers: left top right bottom` | a number is missing |
| `clip <name>: no frame named <frame>` | a misspelt frame, or one that comes later in the file |
| `rate takes a whole number, at least 1` | |
| `a rule is: when <condition> [and <condition>]... -> <clip>` | no `->`, or more than one word after it |
| `conditions are joined with ...` | an unknown operator, or a missing `and` |
| `no clip named <clip>` | a misspelt clip in a rule |
| `unknown entry <word>` | a line that starts with anything else |
| `there must be at least one clip` | reported as line 0 |
