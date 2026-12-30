---
id: DOC-012
title: "Determinism and replays"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [frame-lifecycle.md]
related: [../csharp/build-checks.md, ../guides/replays.md, ../guides/preload-files.md]
---

<!-- page: DOC-012 -->
# Determinism and replays

A replay here is not a film. It is a note of what the player pressed, from which the engine plays the whole stage again. That makes replays
tiny and exact, and it puts one demand on every script.

## What a replay stores

For each stage, a replay file holds the **seed** of the random generator and the **keys** held on each frame: the arrows, shot, bomb, slow
movement and the two user keys. Next to these it keeps a few things so that the stage can start from the same place: what was carried over from the stage before,
the common data areas the package named, and which [bullet programs](#bullet-program-hashes) ran. There are no positions in it, no bullets and no
score per frame. All of that is worked out again.

## What must come out the same

Given the same seed and the same keys, the stage must do the same things in the same frames. If a script decides anything by a value that differs
between two runs, a bullet goes elsewhere, the recorded player walks into it, and the rest of the replay is nonsense. It is said to *drift*.

```mermaid
flowchart LR
  Seed[Recorded seed] --> S[Stage]
  Keys[Recorded keys] --> S
  Start[Carried state and named areas] --> S
  S --> Out[Same bullets, same score, same end]
  Clock[Clock, frame rate] -. must not decide anything .-x S
  Raw[Raw keyboard, mouse] -. must not decide anything .-x S
  Load[How long a load took] -. must not decide anything .-x S
  Rnd[Other random generators] -. must not decide anything .-x S
```

The engine keeps its side: tasks run in a fixed order, events are delivered at a fixed point, bullet programs give the same bits on every
machine. The rest is up to the script. Only what can change the *game* matters. A sparkle on the title screen may use any random number it
likes.

## Random numbers

**Use the stage's random generator only**: `Stage.Rand` and `Stage.RandInt` (`Stage.rand`, `Stage.randInt`), and `Rng.Range` or `Rng.Angle` inside a bullet
description, which draw from it too. It starts from the recorded seed, so the hundredth number is the same in the replay, as long as ninety-nine
were drawn before it. That is also why a purely visual effect should not draw from it on some machines and not on others.

`System.Random` in C# starts from somewhere new every time, and the build warns about it (DMK2006). Luau has no `math.random` for the same reason.

## Input, clocks and loads

**Input actions replay, raw input does not.** `Actions` reads the recorded virtual keys. `Input`'s keyboard and mouse functions read the
machine in front of you, which during a replay is someone watching. A virtual key of your own can be recorded too, once it is added with
`Input.AddReplayTarget` / `Input.addReplayTarget`.

**Clocks differ on every run.** The time, the measured frame rate and everything in `GameSystem` / `@std/engine/system` are for showing, not for
deciding. Count frames instead.

**Never let load time decide gameplay.** A file loaded in the background is ready after three frames today and after nine tomorrow. A stage that
waits for one has a different length every time. Loads belong in the package, [before the stage starts](../guides/preload-files.md).

**The pause menu must change nothing**, because a replay never pauses: a listener that adds a life when the player resumes adds it only in the
original run. For the same reason a stage that plays back a replay cannot be paused, and while one plays, a Luau script's file writes are refused.
Watching a recording should not alter the high score.

Numbers have a trap of their own. C# has `float`, and Luau's numbers are doubles. A calculation ported from one to the other may differ in the
last digit, and enough frames turn that into a pixel. Where it must match, Luau rounds with `math.fround`.

## Bullet program hashes

A [bullet program](bullet-control.md) is a file, and files get edited. A changed program would move its bullets differently, so a recording
notes a hash of the compiled code of each program it ran. If a hash no longer matches, the engine **refuses to play the replay** and names the
program, rather than showing something that never happened. A package can ask first and grey the entry out. The flag
`--replay-ignore-program-hash` plays it anyway. Scripts themselves are not hashed, so after changing a stage, its old replays are yours to
distrust.

## Why continues are not recorded

A continue is a decision outside the stage: the stage has stopped, the package shows a screen, and the player comes back with three lives. None
of that is in the stage's keys, so the recording stops being true at that moment. The engine marks it as continued and will not save a file
that holds it. The alternative, recording the package's screens as well, would tie every replay to the menus of the version it was made in.

In practice: [Save and play replays](../guides/replays.md). The diagnostics that catch the mistakes above in C# are listed in
[Build diagnostics](../csharp/build-checks.md).
