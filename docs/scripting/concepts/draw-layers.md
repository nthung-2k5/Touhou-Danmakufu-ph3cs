---
id: DOC-013
title: "Draw layers and what covers what"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [coordinates.md]
related: [../reference/draw-layers.md, ../guides/draw-layers.md]
---

<!-- page: DOC-013 -->
# Draw layers and what covers what

Many things share the screen, and something has to decide which one is in front. In this engine that is the job of named layers.

## Names instead of numbers

The original engine gave each object a *render priority*, a number from 0 to 100. Numbers run out, and they say nothing: why is the boss at 50 and
what may go at 51? Here an object is on a layer with a name, such as `bullets` or `hud`, and a game adds names of its own **next to** existing
ones: "bomb, just above bullets". The order is a list the engine keeps, so there is always room between two names.

A name is defined for as long as scripts run. Every script that uses it may define it, in the same way, without asking whether another has. Once
the last script has ended, the names go, so a restarted stage starts from a clean list.

## Three spaces

The layers come in three groups, drawn one after the other:

```text
 front   +----------------------------------------------------------+
   ^     |  Screen      transition                                  |  screen pixels
   |     |              menu.highlight                              |
   |     |              menu                                        |
   |     |              overlay                                     |
   |     +----------------------------------------------------------+
   |     |  Frame       hud.top         \ stay put                  |  playfield pixels,
   |     |              hud             /                           |  cut off at the
   |     |              - - - - - - - - - - - - - - - - - - - - - - |  playfield's edge
   |     |              effects.top     \                           |
   |     |              effects          |                          |
   |     |              bullets          |                          |
   |     |              enemies = items  | moved by the 2D camera   |
   |     |              player =         |                          |
   |     |                magiccircle    |                          |
   |     |              background.top   |                          |
   |     |              background      /                           |
   |     +----------------------------------------------------------+
   |     |  Background  panel.text                                  |  screen pixels
   |     |              panel                                       |
 back    |              backdrop                                    |
         +----------------------------------------------------------+
```

`Background` is the artwork around the playfield and the panel with the score. `Frame` is the playfield itself. `Screen` lies over everything:
menus and fades. The exact list, with the C# constants, is in [Built-in draw layers and layer ranges](../reference/draw-layers.md).

Two pairs share one place, marked `=`: `enemies` with `items`, and `player` with `magiccircle`. They are two names for the same layer.

The spaces exist because they differ in more than order. Positions on a frame layer are in playfield pixels, and what sticks out of
the playfield is cut off. Positions on the other two are in screen pixels.

## Which layers the 2D camera moves

The 2D camera shakes, zooms and turns the playfield. It takes the layers up to `effects.top` with it and leaves `hud` and `hud.top` alone,
because a life bar that shakes with an explosion cannot be read. A layer you define takes this over from its neighbour unless you say otherwise.
A cut-in portrait next to `effects` that should hold still while the field shakes is the usual reason to say so.

## Order within a layer

On one layer, what was made later is drawn over what was made earlier. When that is not enough, each object has a **draw order**, a number that is
0 at first, and the higher number is in front. Calls such as `BringToFront` only pick such a number for you, once. They are not a relation: an object
brought in front of another does not follow it when that one moves later.

Order is about looks alone. **It never changes the order objects are updated in, so it cannot make a replay drift**, and you may rearrange a
screen without a second thought.

There is one exception to "later is in front". 3D objects that test and write depth hide each other by their distance from the camera, whatever
their order, as in [the 3D scene](3d-scene.md).

## Where the engine draws bullets

Bullets, items, enemies and the player are drawn by the engine rather than as objects of yours. On their layer they come just in front of
everything of yours with draw order 0, and behind anything with a higher number. So a sprite on `bullets` is under the bullets unless you raise it.
If something should go *between* bullets and items, put it on a layer between them, not into their order.

To use all this, see [Add draw layers and change draw order](../guides/draw-layers.md).
