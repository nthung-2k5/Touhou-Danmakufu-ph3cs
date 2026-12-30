---
id: DOC-022
title: "Members by kind of drawn object"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md]
related: [../guides/sprites.md, ../guides/primitives.md, ../guides/3d-backgrounds.md]
---

<!-- page: DOC-022 -->
# Members by kind of drawn object

Which object has which members. Each member is described in the API reference: [C#](../csharp/api/README.md),
[Luau](../luau/api/objects.md).

## Shared members

Every object a script draws with has these (`DanmakufuObject`).

| | C# | Luau | At first |
| --- | --- | --- | --- |
| angles, in degrees | `Angle`, `AngleX`, `AngleY`, `AngleZ` | `angle`, `angleX`, `angleY`, `angleZ` | 0 |
| colour, multiplied in | `Color` (`Rgb`) | `color` (`Types.rgb`) | white |
| opacity | `Alpha` | `alpha` | 255 |
| blend mode | `BlendMode` | `blendMode` (`Enums.BlendMode`) | alpha |
| shown or not | `Visible` | `visible` | true |
| layer and order | `DrawLayer`, `DrawOrder` | `drawLayer`, `drawOrder` | with the bullets, 0 |
| placed relative to another object | `RelativeObject` | `relativeObject` | none |
| shader | `SetShader`, `ResetShader`, `SetMaterial` | `setShader`, `resetShader`, `setMaterial` | the engine's |
| deletion | `Delete()`, `Dispose()`, `IsDeleted`, `Deleted` | `delete()`, `isDeleted`, `deleted` | |
| frames it has lived | `ExistFrame` | `existFrame` | 0 |

## 2D and 3D placement

| Kinds | C# | Luau |
| --- | --- | --- |
| drawn flat: `Sprite2D`, `SpriteList2D`, `Primitive2D`, `Text`, `ParticleList2D` | `IObject2D`: `Position`, `Scale` as `Vector2` | `position`, `scale` as `Types.vec2(x, y)` |
| in the 3D scene: `Sprite3D`, `Primitive3D`, `Mesh`, `Trajectory3D`, `ParticleList3D` | `IObject3D`: `Position`, `Scale` as `Vector3` | `position`, `scale` as `Types.vec3(x, y, z)` |

- **2D objects are drawn at z 0, without depth**, and with a z scale of 1. A `z` in a Luau table given to one is left out.
- `Sprite3D` also has `Billboard` / `billboard`, which turns it to the camera.
- A `Mesh` drawn with `Coordinate2D` / `coordinate2D` uses the 2D view.

## Textures and rectangles

| | Which kinds | C# | Luau |
| --- | --- | --- | --- |
| texture, filter | all but `Text` and `Mesh` | `SetTexture`, `SetTextureFilter` | `setTexture`, `setTextureFilter`, `filterMin`, `filterMag`, `filterMip` |
| part of the texture | `Sprite2D`, `Sprite3D`, `SpriteList2D`, `ParticleList2D`, `ParticleList3D` | `SourceRect` | `sourceRect` |
| where it goes, around the position | the same | `DestRect`, `SetDestCenter()`, `SetSourceDestRect(rect)` | `destRect`, `setDestCenter()`, `setSourceDestRect(rect)` |

- A rectangle is x, y, **width, height**, in texture pixels.
- **A rectangle that was not set means the whole texture**, for `Sprite2D`, `Sprite3D` and `SpriteList2D`. Particle lists have no such
  default: set both.
- `SetDestCenter()` makes the quad as big as the source rectangle and centres it on the position. Call it after setting the source rectangle.
- A source rectangle keeps its fractions. With the linear filter, an edge between two texture pixels shows a blend of both.
- A `Mesh` takes its textures from its model file. `Text` draws glyphs.

## Depth

Only the kinds in the 3D scene.

| | C# | Luau | What it does |
| --- | --- | --- | --- |
| write depth | `ZWrite` | `zWrite` | hides what is behind it and tests depth |
| test depth | `ZTest` | `zTest` | is hidden by what is in front of it |
| culling | `CullingMode` (`CullMode`) | `cullingMode` (`Enums.CullMode`) | which side of a face is not drawn |

## Stage objects with a picture

Enemies and the player are stage objects drawn from a picture of their own.

| | C# (`StgSpriteObject`) | Luau (`@std/game/stgsprite`) |
| --- | --- | --- |
| texture and rectangles | `SetTexture`, `SetSourceRect`, `SetDestRect`, `SetDestCenter` | the same in camelCase |
| animation file | `Animate(path)`, `Anim`, `StopAnimating()` | `animate(path)`, `anim`, `stopAnimating()` |
| looks | `SetColor`, `SetAlpha`, `SetBlendMode`, `SetScale`, `SetAngleZ`, `SetVisible` | `color`, `alpha`, `blendMode` ... ([@std/game/stgobject](../luau/api/stgobject.md)) |

Shots and items take their picture from a [sheet](shot-item-sheets.md). The numbers that float up when an item is picked up react
only to being hidden or shown.
