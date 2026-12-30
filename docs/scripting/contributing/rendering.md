---
id: DOC-073
title: "How a frame is rendered"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md, ../concepts/draw-layers.md]
related: [../concepts/draw-layers.md, ../guides/transitions.md]
---

<!-- page: DOC-073 -->
# How a frame is rendered

> **Developer scope.** This explains the engine's renderer. To draw from a script, see [Draw layers](../concepts/draw-layers.md).

## Layers and sub-layers, and their script names

The renderer knows three *render layers*. They differ in how things on them are drawn:

| Render layer | Script layers | Camera | Depth | Area |
| --- | --- | --- | --- | --- |
| Background | `backdrop`, `panel` ... | none | no | the whole picture |
| World | `background` to `hud.top` | 3D camera, 2D camera | yes, for 3D objects | the playfield |
| Stage | `overlay` and above | none | no | the whole picture |

Each is divided into *sub-layers*, which are only an order. A script's layer name stands for one sub-layer of one render layer. Sub-layers have numbers, but the
numbers say nothing about the order: that is a list of its own, so that a script can put a new layer between any two.

An object does not draw itself when the script changes it. Every frame, each visible object is put into the queue of its sub-layer, and the renderer works through
the queues. Afterwards they are emptied.

## Texture passes first

Scripts can ask for a range of layers, or one object, to be drawn into a texture. These requests are collected during the frame and carried out before anything else,
in the order they were made. The layers drawn afterwards may show the result, so it has to exist by then.

## Seed, draw, composite

The picture is built up in one texture, the *accumulator*. Each render layer goes through three steps:

```mermaid
graph TD
  TP[Texture passes] --> A0
  subgraph "for each of Background, World, Stage"
    A0[(accumulator)] -- "seed: copy" --> T[layer target]
    T -- "draw its sub-layers" --> T
    T -- "composite: copy back, or through an effect shader" --> A1[(accumulator)]
  end
  A1 --> TO[held transition picture on top]
  TO --> LF[copy kept as 'last frame']
  LF --> DP["display pass: scaled into the window"]
  DP --> OV["overlay: menus and error panel"]
  OV --> SW[swap buffers]
```

- **Seed:** the target starts as a copy of what there is so far. The Background has nothing below it and is cleared instead.
- **Draw:** its sub-layers, from the back to the front. With multisampling this happens in a second, multisampled image that is then resolved.
- **Composite:** the result goes back into the accumulator, by a plain copy, or through a full-screen shader if the layer has an effect.

One target for all three would be simpler and would save two copies. The separate ones are there because the World needs a depth buffer and the others must not have
one, and because an effect can then treat a layer by itself.

> **Only `FrameRenderer::render()` may begin a render pass.** Everything else, scripts and scenes included, only fills queues and makes requests. OpenGL state is
> shared by all, and a draw call in the middle of a script's frame would find it in any condition. `GLState` also skips changes that change nothing, so code that
> calls OpenGL directly must reset it afterwards.

## Blend modes that read the picture

Multiply, shadow and inversion calculate with the colour that is already there. That is why a layer is seeded. A layer drawn on transparent black and only then
laid over the rest would multiply with nothing.

## Display scaling and overlay

The accumulator has the size the game draws in, 640 by 480 for example. The *display pass* brings it into the window with the chosen scaling, keeps its
proportions, and leaves black bars. Only here does the window's size matter, so nothing before it depends on the player's settings.

Text and panels of the engine itself go into a separate overlay, laid over the finished picture.

> **The origin is at the top left until the present passes.** All targets use a clip space with the origin at the upper left and depth from 0 to 1, as Direct3D has it,
> since the engine's matrices come from there. Only the window's own buffer begins at the bottom. The display pass and the overlay switch over, and the renderer
> switches back at the end. A new pass that draws into a texture must not flip anything.

## The text glyph atlas

Drawing text through the font library for every change is slow. So each character is drawn once, white, into an *atlas*: a texture of 1024 by 1024 pixels with many
characters. A text object is then a row of rectangles that show parts of the atlas, usually a single draw call.

Colour and gradient come from the corners of the rectangles, so one character serves all colours. Size, style and outline are part of the drawn character, and
need their own copies. One open font for each such combination is shared by all texts. That sharing saves about 3 ms for a new text.

The price: a text that is scaled up strongly gets blurred, since its characters are pictures. Give it the size it is shown in.

## Transitions and the screen texture

Two more pictures are kept for special use:

- **The last frame.** At the start of a transition, the picture of the frame before is copied and laid over everything, above all three layers. The renderer owns it,
  not a stage. So it stays while one stage is torn down and the next is loaded, and there is no black frame between
  them. See [Fade between stages](../guides/transitions.md).
- **The screen texture.** A shader may read what has been drawn so far. A picture cannot be read while it is drawn into, so it is copied first: once for each
  sub-layer, when the first object there asks for it. Objects of one sub-layer share the copy. A copy for every object would be exact, and far too slow.
