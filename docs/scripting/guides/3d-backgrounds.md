---
id: DOC-053
title: "Make a 3D background"
type: how-to
track: none
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/3d-scene.md]
related: [../concepts/3d-scene.md, preload-files.md]
---

<!-- page: DOC-053 -->
# Make a 3D background

**Goal:** a scrolling 3D scene behind the stage.

**You need** to know the [3D scene and its camera](../concepts/3d-scene.md).

```text
 from the side                              y (up)
        camera                              |
          O                                 |
           \  radius 550                    |
            \                               |
  elevation  \                              |
  ------------ + focus (0, 0, 0) ------------------------------ z
  [ copy 1 of the ground ][ copy 2 ][ copy 3 ]   each moves along z, and goes to the back when it is past
```

<!-- TODO(visual): screenshot of the finished background. -->

## Load a model

The engine reads glTF 2 (`.gltf`, `.glb`), `.fbx` and `.obj`. The textures come from the model's own files.

```csharp
if (!await Mesh.PreloadAsync(ScriptDirectory + "forest.glb")) Console.Error.WriteLine("forest.glb could not be loaded");
var forest = new Mesh { DrawLayer = "background" };
forest.Load(ScriptDirectory + "forest.glb");
```

```lua
local path = script.directory() .. "forest.glb"
if not Flow.await(Objects.Mesh.preloadAsync(path)) then warn("forest.glb could not be loaded") end
local forest = Objects.Mesh.new{ drawLayer = "background" }
forest:load(path)
```

> **Load models before the stage starts**, in the package. A model that is loaded in the middle of play stops the game for a moment, and waiting for one
> inside a stage makes its replays go wrong. See [Load files without stalling](preload-files.md).

By default a model is lit. For scenery that should look just like its texture, give it the built-in shader that ignores light but keeps the fog:

```csharp
ground.SetShader("builtin:unlit3d");
```

```lua
ground:setShader("builtin:unlit3d")
```

## Place and turn it

Position and scale are in the units of the scene, not in pixels. Angles are degrees around each axis:

```csharp
ground.Position = new(0, -50, 200);
ground.Scale = new(2, 2, 2);
ground.Angle = new(0, 90, 0);         // a quarter turn around the vertical axis
```

```lua
ground.position = Types.vec3(0, -50, 200)
ground.scale = Types.vec3(2, 2, 2)
ground.angle = Types.vec3(0, 90, 0)   -- a quarter turn around the vertical axis
```

Models hide each other by distance. Flat pictures and shapes in the scene (`Sprite3D`, `Primitive3D`) hide behind models, but do not hide what is behind
them unless you set `ZWrite = true`.

## Aim and move the camera

The camera circles around a point. Say where the point is, how far away the camera stands, how high (elevation) and at which side (azimuth):

```csharp
Camera.Set(focus: Vector3.Zero, radius: 550, elevationDegrees: 35, azimuthDegrees: 90);
while (true)
{
    Camera.AzimuthAngle += 0.2f;      // slowly around the scene
    yield return Wait.Frame;
}
```

```lua
local Camera = require("@std/draw/camera").Camera
Camera.set(Types.vec3(0, 0, 0), 550, 35, 90)
while true do
  Camera.setAzimuthAngle(Camera.getAzimuthAngle() + 0.2)   -- slowly around the scene
  yield()
end
```

**To look from a fixed place instead**, switch the mode. The focus is then where the camera stands:

```csharp
Camera.SetMode(CameraMode.LookAt);
Camera.Focus = new(0, 100, -300);
Camera.SetLookAt(new(0, 0, 0));
```

```lua
local Camera = require("@std/draw/camera").Camera
Camera.setMode(Camera.Mode.LookAt)
Camera.setFocus(Types.vec3(0, 100, -300))
Camera.setLookAt(Types.vec3(0, 0, 0))
```

- Things nearer than the near distance or farther than the far distance are not drawn. They are 10 and 2000 unless you change them with
  `Camera.SetPerspectiveClip(near, far)`. **The near distance is at least 1**; a smaller number counts as 1.
- The camera returns to its defaults when the stage ends.
- There is one 3D camera. Every 3D object is seen through it.

If the scene is empty: is the model in front of the camera, between the two distances, and as large as you think? A model made in metres is tiny next to a radius
of 550. Try a scale of 100.

## Add fog

Fog hides where the scene ends. Give the distance where it starts, the distance where nothing else is seen, and its colour:

```csharp
Fog.Set(start: 400, end: 1000, 32, 32, 48);
Fog.Disable();
```

```lua
local Fog = require("@std/draw/camera").Fog
Fog.set(400, 1000, 32, 32, 48)
Fog.disable()
```

It works on 3D objects only. Nothing is drawn where there is no model, so the space behind the scene does not take the fog's colour. Put a sprite in that colour
behind it, on `background` too.

## Scroll without a seam

Move the scene, not the camera, and use several copies. When one has passed the camera, put it back at the far end:

```csharp
const float Length = 1000;               // of one copy, along z
var tiles = new Mesh[3];
for (int i = 0; i < 3; i++)
{
    tiles[i] = new Mesh { DrawLayer = "background", Position = new(0, 0, (i - 1) * Length) };
    tiles[i].Load(ScriptDirectory + "forest.glb");
}
while (true)
{
    foreach (Mesh tile in tiles)
    {
        float z = tile.Position.Z + 1;
        if (z > Length) z -= 3 * Length;
        tile.Position = new(0, 0, z);
    }
    yield return Wait.Frame;
}
```

```lua
local LENGTH = 1000                      -- of one copy, along z
local tiles = {}
for i = 1, 3 do
  local tile = Objects.Mesh.new{ drawLayer = "background", position = Types.vec3(0, 0, (i - 2) * LENGTH) }
  tile:load(script.directory() .. "forest.glb")
  tiles[i] = tile
end
while true do
  for _, tile in tiles do
    local z = tile.position.z + 1
    if z > LENGTH then z -= 3 * LENGTH end
    tile.position = Types.vec3(0, 0, z)
  end
  yield()
end
```

The model has to fit on to itself at both ends. Loading the same file again costs nothing: the copies share it. Let the fog end before the last copy does.

To use the engine's own mountains, you need no code: `Background = "IceMountain"` / `--@background IceMountain`.

## Convert an old .mqo model

The engine does not read the `.mqo` models of old scripts. A script in the engine's source folder turns them into `.obj`:

```powershell
python tools/mqo2obj.py path\to\model.mqo path\to\output
```

It writes the `.obj` and its `.mtl`. Textures in `.bmp` are turned into `.png` beside them, which needs the Python package Pillow. **Copy textures of other
formats yourself**; the script does not.
