---
id: DOC-052
title: "Draw your own shapes with primitives"
type: how-to
track: none
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../reference/drawn-objects.md]
related: [../reference/drawn-objects.md, ../shaders.md]
---

<!-- page: DOC-052 -->
# Draw your own shapes with primitives

**Goal:** draw a shape no sprite can make: a gradient, a ribbon, a ring, a wave.

**You need** the list of [what each object has](../reference/drawn-objects.md).

## Draw a square from two triangles

A shape is made of triangles, and each triangle of three points, the **vertices**.

```text
  C#: counted from 0          Luau: counted from 1

   0 ------- 1                 1 ------- 2
   |       / |                 |       / |
   |     /   |                 |     /   |
   |   /     |                 |   /     |
   2 ------- 3                 3 ------- 4

  0 1 2   and   2 1 3         1 2 3   and   3 2 4
```

1. Create the object and say how many vertices it has. New ones are at 0, 0, white and opaque.
2. Place them, relative to the object's position.
3. Give the order, three numbers for each triangle.

```csharp
var quad = new Primitive2D { VertexCount = 4, DrawLayer = "effects", Position = new(192, 100) };
quad.Positions.Set([new(0, 0, 0), new(64, 0, 0), new(0, 64, 0), new(64, 64, 0)]);
quad.Colors.Fill(new Rgba(255, 128, 128, 200));
quad.Indices.Set([0, 1, 2, 2, 1, 3]);
```

```lua
local quad = Objects.Primitive2D.new{ vertexCount = 4, drawLayer = "effects", position = Types.vec2(192, 100) }
quad.positions:set({ Types.vec3(0, 0), Types.vec3(64, 0), Types.vec3(0, 64), Types.vec3(64, 64) })
quad.colors:fill(Types.rgba(255, 128, 128, 200))
quad.indices:set({ 1, 2, 3, 3, 2, 4 })
```

> **C# counts vertices from 0, Luau from 1**, in the index list too. Only Luau's old calls such as `setVertexPosition(index, ...)` count from 0.

## Change one vertex

```csharp
quad[3] = quad[3] with { Color = new Rgba(255, 0, 0, 128) };     // quad[3].Color = ... does not compile
quad.Positions[0] = new(-8, -8, 0);
```

```lua
quad[4] = { color = Types.rgba(255, 0, 0, 128) }                 -- sets only the parts given
quad.positions[1] = Types.vec3(-8, -8)
```

An index past the last vertex is an error.

## Change every vertex in one call

Each element you set is a call into the engine. For a shape that changes every frame, fill an array of your own and set it whole. That is one call however
many vertices there are.

This is a waving ribbon, 32 points along its top edge and 32 along the bottom:

```csharp
const int Points = 32;
var ribbon = new Primitive2D
{
    PrimitiveType = PrimitiveType.TriangleStrip,     // each vertex after the second adds a triangle; no index list needed
    VertexCount = Points * 2,
    DrawLayer = "effects",
};
var line = new Vector3[Points * 2];
for (int frame = 0; ; frame++)
{
    for (int i = 0; i < Points; i++)
    {
        float wx = i * 12, wy = 200 + 20 * MathDeg.Sin(i * 20 + frame * 4);
        line[i * 2] = new(wx, wy, 0);
        line[i * 2 + 1] = new(wx, wy + 16, 0);
    }
    ribbon.Positions.Set(line);
    yield return Wait.Frame;
}
```

```lua
local POINTS = 32
local ribbon = Objects.Primitive2D.new{
  primitiveType = Enums.PrimitiveType.TriangleStrip,  -- each vertex after the second adds a triangle; no index list needed
  vertexCount = POINTS * 2,
  drawLayer = "effects",
}
local line = table.create(POINTS * 2) :: { Types.Vec3 }
local frame = 0
while true do
  for i = 0, POINTS - 1 do
    local wx, wy = i * 12, 200 + 20 * Deg.sin(i * 20 + frame * 4)
    line[i * 2 + 1] = Types.vec3(wx, wy)
    line[i * 2 + 2] = Types.vec3(wx, wy + 16)
  end
  ribbon.positions:set(line)
  frame += 1
  yield()
end
```

`Fill` / `fill` gives every vertex the same value. To move, turn or fade the whole shape, change the object's `Position`, `AngleZ` or `Alpha` instead.

## Share vertices with an index list

Corners that belong to several triangles need only one vertex. The [square](#draw-a-square-from-two-triangles) has 4 vertices and 6 indices instead of 6
vertices.

- Without a list, the vertices are drawn as they are numbered. `Reset()` / `reset()` goes back to that.
- An index that is no vertex is an error, so set `VertexCount` first.
- If you make `VertexCount` smaller than the list needs, the list is dropped.

**A shape has at most 65536 vertices.** Use several objects for more.

## Texture a shape

Set the texture, then say which point of it each vertex shows. `Uvs` are fractions: 0, 0 is the top left corner of the texture and 1, 1 the bottom right.

```csharp
quad.SetTexture(ScriptDirectory + "paper.png");
quad.Uvs.Set([new(0, 0), new(1, 0), new(0, 1), new(1, 1)]);
quad.SetVertexUVT(3, 128, 128);          // the same in pixels, for one vertex
```

```lua
quad:setTexture(script.directory() .. "paper.png")
quad.uvs:set({ Types.uv(0, 0), Types.uv(1, 0), Types.uv(0, 1), Types.uv(1, 1) })
quad:setVertexUVT(3, 128, 128)           -- the same in pixels; this old call counts from 0
```

Set the texture before you use pixels, because they are turned into fractions with its size. To make a texture run along a shape, add a little to the fractions
every frame.

A `Primitive3D` works the same in the 3D scene, and has `Normals` for light. To do more with a shape's looks, give it a [shader](../shaders.md).
