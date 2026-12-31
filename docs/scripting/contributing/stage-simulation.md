---
id: DOC-076
title: "How a stage runs and ends"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md, ../concepts/determinism.md]
related: [../concepts/frame-lifecycle.md, ../guides/play-stages.md]
---

<!-- page: DOC-076 -->
# How a stage runs and ends

> **Developer scope.** This explains the engine's code behind a stage. What a script sees of it is in [What happens in a frame](../concepts/frame-lifecycle.md).

Everything here follows from one demand: **a recorded stage must play back exactly**, on another machine and in either language. So the order of things is fixed, and
written in one place wherever possible.

## Framework tasks, then script tasks

A stage has two task lists. The *framework's* holds what the engine adds to every stage: first the events of the last frame, then the player, the panel, the boss
scene. The *script's* list holds the main loop and what it starts.

Each frame, the framework's list runs first. So a listener hears what happened in the last frame before the script goes on. A task that a listener
starts belongs to the framework's list.

The rules exist once, for both languages: `StageRules` (`script_core/`) decides which frames run, how the stage ends, and what happens to its pauses, slow motion,
replay and trace. It never touches a task, since those live in the script's language. It answers with an action to carry out: run the frame's tasks, cut the
script's, or tear the stage down. Two small runners do that:

| Runner | Its tasks | Reaches the rules |
| --- | --- | --- |
| `StageRunner`, for Luau | `TaskScheduler` | directly |
| `StageRun`, for C# | `TaskManager` | through `interop/StageRunInterop.hpp` |

What the rules need of the engine (score, player, random seed, recorded keys) is in `EngineStageHost`, also shared.

> **The two runners must still tick and clear their tasks in the same order.** The replay tests hold them together: both languages must produce the same report.

## The scheduler and tasks that start at once

The scheduler runs the tasks of a list once a frame, in the order they were added. A task that fails is logged and removed, and the others go on.

Scripts expect a task they start to run at once, up to its first wait, before the next line. The original did so. The scheduler alone would begin it a frame later. So
the runtime takes the first step itself: it queues the task, to give it its place, and then runs it right there. The scheduler will not touch it again in that frame.
Main loops are not started in this way. They begin with the next tick.

## The order of native work

After the scripts, the engine moves the stage (`StageController::Work`):

1. emitters fire
2. bullet programs run
3. what was deleted in the last frame is removed
4. the player moves
5. shots and lasers move
6. enemies and items move
7. hit areas are registered, and collision is worked out
8. graze is reported
9. bullet programs hear of graze and of leaving, and what they emitted is created
10. picture animations advance

What was deleted stays readable until the next frame's step 3. An event about a shot arrives one frame later, and the shot can still be asked for its place then.

Collision comes after all movement, so nothing depends on which of two objects was moved first.

## How a stage ends, holds and continues

```mermaid
stateDiagram-v2
  [*] --> Running
  Running --> Ending: the script's tasks are done
  Running --> Ending: player out, script's tasks cut
  Running --> GameOverDelay: player out, a delay is set
  Ending --> Finished: 300 frames later, or the player is out
  GameOverDelay --> Finished: delay over
  Running --> Finished: the script closes the stage, or terminate
  Running --> Held: player out, holdWhenOver
  Ending --> Held: holdWhenOver
  Held --> Running: continue with new lives
  Held --> Finished: close
  Finished --> [*]
```

- **Ending** lasts 300 frames, so that the last bullets can leave.
- **Held** exists for packages. The stage has its result and is frozen, but all is still on the screen, behind a "continue?" menu. A stage that is held because the
  player went out keeps its tasks as they are. So a continue goes on from the very same frame.
- **Finished** first reads what the next stage may take over (score, lives, position), then writes the trace, then stops all tasks, and last wipes the stage. The order
  matters: afterwards there is nothing left to read.

A continued stage cannot be saved as a replay. Its recording stopped at the game over.

## Slow motion and pause

**Pause** stops everything: tasks, shots, player. The runner does not count these frames.

**Slow motion** leaves frames out. At 30, every second frame is skipped, and nothing of the stage advances in it. The other way would be to move everything by half a
step, but then positions would differ from those of the full speed, and patterns would come out differently.

> **A stage that is played back cannot be paused through the runner.** Its keys are counted by frames, and would no longer fit. The call does nothing then.

## The trace that guards determinism

With a trace, each frame's score, graze, number of shots, player position and lives go into a running hash. Two runs with the same hash did the same. The
regression tests compare it with a stored one.

The hash finds *that* something differs. The samples, one a second, show *when*. The trace does not record every shot's position. That
would be large, and a shot in the wrong place soon changes graze, a hit, or the number of shots anyway.

More: [Run and update the tests](tests.md), [Replay test report](file-formats.md#replay-test-report), [Play stages from a package](../guides/play-stages.md).
