---
id: DOC-008
title: "What happens in one frame"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [tasks-and-frames.md]
related: [tasks-and-frames.md, determinism.md, ../contributing/stage-simulation.md]
---

<!-- page: DOC-008 -->
# What happens in one frame

A script runs for a small part of each frame. The rest belongs to the engine, which moves, tests and draws everything a script has made.
Knowing the order explains most "why is this a frame late" questions.

## The fixed 60 updates a second

The game logic advances at a fixed rate, 60 times a second unless the game folder's [`window.fps`](../reference/th-dnh-def.md) says otherwise,
however fast the display is. A frame is therefore a unit of time you can count in: 60 frames are one second, and a speed is in pixels per
frame. If the machine cannot keep up the game slows down rather than skipping steps, because every step has to happen for a replay to come
out the same. Holding the fast-forward key runs more steps per second, not longer ones.

## Events, then tasks

```mermaid
flowchart TD
  I[Input is read, or taken from the replay] --> L[Finished file loads are handed over]
  L --> EV[Stage events of the last frame are delivered]
  EV --> FT[Framework tasks: player script, HUD, background, boss scene]
  FT --> ST[Your script's tasks, in creation order]
  ST --> EM[Emitters fire]
  EM --> BP["Bullet programs: spawn(), update()"]
  BP --> PM[The player moves by the keys]
  PM --> MV[Shots, enemies and items move]
  MV --> CO[Collision and graze]
  CO --> AC["Bullet programs: graze(), leave(); emitted bullets go live"]
  AC --> AN[Sprite animations pick their frame]
  AN --> DR[Render]
```

The first thing in a stage's frame is the news from the last one: grazes, hits, collected items. Then the framework's own tasks run, the ones
that make a stage a stage, and then yours. By the time your main loop continues, the listeners you connected have already been told.

A stage that a package started runs inside the package's own tasks, so a HUD the package owns is brought up to date after the stage's tasks,
with this frame's numbers.

## Emitters and bullet programs

An emitter stands in for a task that fires from an object every few frames, so it runs exactly where such a task would have: after the
scripts, before anything moves. Bullet programs follow, all bullets of one program together, so they see the changes scripts made to a
bullet in the same frame.

## Movement, collision and graze

The player moves first, by the keys. Then every shot, enemy and item moves by its speed and angle. Only then are shapes compared, once, at
the places where things ended up. **Because shapes are tested once a frame, something fast can pass through something thin**: a bullet that
moves 40 pixels a frame is never tested halfway. Wide shapes, a capsule along the path, or a lower speed are the answers.

What the test finds is not reported on the spot. Hits and grazes go into a queue, and the queue is delivered at the start of the next frame.

## Drawing

The picture is drawn last. Bullets, enemies, items and the player appear where the movement left them, and your own sprites and texts as your
tasks left them. The animation files of enemies and the player choose their frame just
before that, so they show the direction the object actually went. Nothing about drawing feeds back into the game.

## What this order means for a script

- **Stage events arrive at the start of the next frame.** A shot that hit the player is reported one frame later, and by then it is
  usually deleted. Events name objects that may be gone.
- A bullet fired this frame is moved this frame, unless it has a spawn delay.
- A position you set in a task is where the object *starts* the frame's movement. An object with a speed is drawn a step further on.
- Asking whether two objects touch (`IsIntersected`, `isIntersected`) answers for the last frame's test, since this frame's has not run.
- While a stage is paused none of the steps after input run, which is why the pause menu may not change anything the stage depends on.

The engine side of the same story is in [How a stage runs and ends](../contributing/stage-simulation.md).
