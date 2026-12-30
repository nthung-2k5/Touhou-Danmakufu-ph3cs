---
id: DOC-010
title: "The 3D scene: axes, transforms and the camera"
type: explanation
track: concepts-book
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [coordinates.md]
related: [../guides/3d-backgrounds.md, ../reference/shader-language.md]
---

<!-- page: DOC-010 -->
# The 3D scene: axes, transforms and the camera

Stage backgrounds are three-dimensional: a floor that scrolls, mountains, fog. They share the playfield with the flat bullets drawn over
them, but they live in a world with other rules. This page is about that world.

## A left-handed world with Y up

In the 3D scene x points right, **y points up** and z points away from a viewer who looks along it. That is a left-handed system, the one
Direct3D and the original engine used, and the opposite of the playfield, where y runs down.

```text
        y (up)
        |      z (away)
        |     /
        |    /
        |   /
        |  /
        | /
        +----------------- x (right)
```

Units are whatever the models are made in. Only the ratio to the camera's distance matters.

## From model to screen

A point of a model passes through a chain of transforms before it is a pixel:

```mermaid
flowchart LR
  M[Model point] -->|"scale, turn, move"| W[World]
  W -->|view: camera| V[Seen from the camera]
  V -->|projection: 45 degrees high| P[Clip space, depth 0 to 1]
  P --> F[Playfield]
```

An object is scaled first, then turned, then moved. **It turns by roll (Z) first, then pitch (X), then yaw (Y)**, whatever order you set the
angles in. The usual floor shows why the order is worth knowing: a flat sprite laid down with an x angle of -90 still turns in place with its z
angle, because the roll happens while it is still upright.

An object can also hang on another one (`RelativeObject`, `relativeObject`). Its transform is then applied inside the other's.

Scripts can read the matrices. They are **row-vector and left-handed, with a depth from 0 to 1**, the convention of `System.Numerics` and
Direct3D: a point is multiplied from the left. Shaders see the same matrices in OpenGL's column form.

## The orbiting camera

By default the camera circles a **focus** point and looks at it. Three numbers place it: the **radius** (how far), the **elevation** (how high
above the horizon) and the **azimuth** (which way round).

```text
   side view                               top view (from +y)

          * camera                                  z
         /|                                         |
 radius / |                                         |   * camera
       /  |                                         |  /
      /   |                                         | / radius (flattened)
     / elevation                                    |/ azimuth
    *-----+------ horizon                 focus     *---------- x
  focus
```

At azimuth 0 the camera stands on the +x side of the focus; growing azimuth moves it toward +z. At elevation 90 it looks straight down. After a
reset the azimuth is 15 and the elevation 45. Yaw, pitch and roll then turn the camera where it stands, which is how to look a little past the
focus, or to tilt the horizon.

Scrolling a background usually means moving the *focus*, not the scenery: the camera follows it, and nothing else has to change.

## The look-at camera

The other mode is a camera you place yourself. In look-at mode the focus is where the camera **stands** and a second point is what it looks at.
Radius, elevation and azimuth do nothing then. It suits a flight along a path; the orbit suits almost everything else.

## How model files are converted

Model files come in many conventions, and the engine converts them all to its own as it loads them: the z axis is flipped to make them
left-handed, the winding of triangles and the v texture coordinate with it. Faces are split into triangles, and a model without normals gets
smooth ones. So a `.glb` out of a right-handed tool such as Blender arrives upright, but it is worth checking once which side of it faces the
camera.

## Depth, fog and flat 2D objects

Objects of the 3D scene hide each other by distance when they test and write depth, whatever order they are drawn in. Flat 2D objects
(sprites, text, bullets) have no depth: they are painted in [layer order](draw-layers.md), on top of what is there.

What is nearer than the near clip distance or farther than the far one is cut off. These are 10 and 2000 after a reset. A large gap between
the two costs depth precision, which shows as surfaces flickering through each other. Fog fades distant objects into one colour between a start
and an end distance, and is also the usual way to hide where the scenery stops.

**The stage resets the camera and the fog when it ends**, so the next one starts from the defaults and sets up what it needs.

To put this to use, see [Make a 3D background](../guides/3d-backgrounds.md); what a `spatial` shader gets of it is in
[The shader language](../reference/shader-language.md).
