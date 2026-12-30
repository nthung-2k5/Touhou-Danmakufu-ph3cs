---
id: DOC-015
title: "Ways to move a bullet"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [frame-lifecycle.md]
related: [../guides/fire-bullets.md, ../guides/pattern-shots.md, ../bullet-programs.md]
---

<!-- page: DOC-015 -->
# Ways to move a bullet

There are five ways to say how a bullet flies, from a few numbers to a task that steers it by hand. They differ in how much each bullet may
decide for itself and in what a thousand of them cost.

## Motions

A **motion** describes a flight in advance: a speed and an angle, perhaps an acceleration and a turn, and changes at given frames. "Fly at 5,
slow down to 1, after 60 frames go for the player at 3" is a motion. The engine takes the whole pattern, motion and shape, in **one native call
however many bullets it makes**, and moves them without coming back to the script.

What a motion cannot do is react. Everything in it is known when the bullet is fired, except where the player is at the moment of an aimed change.

## Emitters

An **emitter** fires a described pattern again and again from an object, for as long as the object exists: a big ball that trails small ones. It
could be a task that waits and fires, and it runs exactly where that task would, but once started it makes no more calls into the script. A hundred
trailing balls cost a hundred emitters, not a hundred tasks.

## Pattern shots

A **pattern shot** is an object you configure once with a pattern, counts, speeds and a list of *transforms* (wait, turn, change the graphic, split
into other angles), and then fire as often as you like. It is the original engine's `ObjPatternShot`, with its vocabulary of roses, polygons and
scatters. It suits ported scripts and patterns that are easier to say in that vocabulary. For new work, motions and programs cover the same ground
with less to look up.

## Bullet programs

A **bullet program** is a small program in a [language of its own](../reference/bullet-program-language.md) that the engine runs on every bullet,
every frame. It can home, wave, split, wait and choose, using the bullet's own memory, the player, the boss and the nearest enemy. Because it is
compiled and works through all bullets of a kind together, ten thousand bullets with a will of their own stay affordable.

Its world is narrow on purpose. It sees no other bullets and cannot call the script. A group of bullets can be steered from outside through a few
shared numbers.

## A task per bullet

Finally, a **task** can hold a bullet and do anything a script can. That is the most freedom at the highest price: each bullet costs a resumption of
script code every frame. For a dozen bullets this is the clearest way and nobody will notice the cost. For a thousand it is the first thing a profile
shows.

## Choosing between them

```mermaid
flowchart TD
  Q1{"Is the whole flight known when it is fired?"} -->|yes| M[Motion]
  Q1 -->|no| Q2{"Does each bullet need to decide something?"}
  Q2 -->|"no, an object should keep firing"| E[Emitter]
  Q2 -->|yes| Q3{"Does it depend on other bullets, sounds or the script?"}
  Q3 -->|no| B[Bullet program]
  Q3 -->|yes| Q4{"More than about a hundred at once?"}
  Q4 -->|no| T[A task per bullet]
  Q4 -->|yes| G["Bullet program with a group steered by one task"]
```

The number in the chart is a rule of thumb, not a limit. The real limit is the stage's: it **holds at most 10000 shots**, whoever moves them, and
fires beyond that are dropped quietly.

The ways mix. A motion gives a programmed bullet its first speed and angle, and a script can take a bullet out of its program for a moment and hand
it back. Start with a motion, and move down the list when it can no longer say what you mean.

See [Fire bullets](../guides/fire-bullets.md), [Build patterns with PatternShot](../guides/pattern-shots.md) and
[Give bullets a program](../bullet-programs.md).
