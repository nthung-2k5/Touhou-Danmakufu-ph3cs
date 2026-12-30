# @std/draw/camera

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/camera")`

The 3D camera that 3D objects of the world layer are seen through: it orbits a focus point at a radius. The stage puts it back to
its defaults when it ends.

```lua
Camera.set(Types.vec3(0, 0, 0), 400, 30, -90)   -- focus, radius, elevation, azimuth
Fog.set(400, 1500, 16, 16, 48)
while true do
  Camera.setAzimuthAngle(Camera.getAzimuthAngle() + 0.2)
  yield()
end
```

## Functions

- `Camera.set(focus: Types.Vec3, radius: number, elevationDegrees: number, azimuthDegrees: number)` - Sets everything at once: the focus {x, y, z}, the distance from it, and the two angles in degrees.
- `Camera.setFocus(value: Types.Vec3)` - SetCameraFocusX / Y / Z: the point the camera orbits.
- `Camera.setRadius(value: number)` - SetCameraRadius: the distance from the focus.
- `Camera.setElevationAngle(value: number)` - SetCameraElevationAngle: the angle above the ground plane, in degrees.
- `Camera.setAzimuthAngle(value: number)` - SetCameraAzimuthAngle: the angle around the vertical axis, in degrees.
- `Camera.getFocus(): Types.Vec3` - GetCameraFocusX / Y / Z: the point the camera orbits.
- `Camera.getRadius(): number` - GetCameraRadius: the distance from the focus.
- `Camera.getElevationAngle(): number` - GetCameraElevationAngle, in degrees.
- `Camera.getAzimuthAngle(): number` - GetCameraAzimuthAngle, in degrees.
- `Camera.setMode(mode: number)` - SetCameraMode: one of Camera.Mode.
- `Camera.setLookAt(point: Types.Vec3)` - SetCameraPosLookAt: the point a LookAt camera looks at.
- `Camera.setYaw(degrees: number)` - SetCameraYaw / SetCameraPitch / SetCameraRoll (degrees): turn the camera on the spot, whatever its mode.
- `Camera.setPitch(degrees: number)` - SetCameraPitch, in degrees.
- `Camera.setRoll(degrees: number)` - SetCameraRoll, in degrees.
- `Camera.getYaw(): number` - GetCameraYaw, in degrees.
- `Camera.getPitch(): number` - GetCameraPitch, in degrees.
- `Camera.getRoll(): number` - GetCameraRoll, in degrees.
- `Camera.setPerspectiveClip(nearPlane: number, farPlane: number)` - SetCameraPerspectiveClip: the nearest and the farthest distance that is drawn (at least 1).
- `Camera.getPosition(): Types.Vec3` - GetCameraX / GetCameraY / GetCameraZ: where the camera is now.
- `Camera.getViewMatrix(): { number }` - GetCameraViewMatrix / GetCameraProjectionMatrix / GetCameraViewProjectionMatrix: 16 numbers in the layout of @std/math/matrix (Direct3D's: left-handed, row by row, for row vectors), so they can go straight into its functions.
- `Camera.getProjectionMatrix(): { number }` - GetCameraProjectionMatrix, in the layout of @std/math/matrix.
- `Camera.getViewProjectionMatrix(): { number }` - GetCameraViewProjectionMatrix: the view matrix times the projection matrix.
- `Fog.set(start: number, finish: number, red: number, green: number, blue: number)` - SetFogParam: linear fog for 3D objects, from `start` to `finish` (distances from the camera), in the colour red, green, blue (0-255 each).
- `Fog.disable()` - SetFogEnable(false): no fog.
- `Camera2D.getFocus(): (number, number)` - Get2DCameraX / Get2DCameraY: the point it looks at.
- `Camera2D.getFocusX(): number` - Get2DCameraX
- `Camera2D.getFocusY(): number` - Get2DCameraY
- `Camera2D.getAngleZ(): number` - Get2DCameraAngleZ, in degrees.
- `Camera2D.getRatioX(): number` - Get2DCameraRatioX: the scale across.
- `Camera2D.getRatioY(): number` - Get2DCameraRatioY: the scale down.
- `Camera2D.getRatio(): number` - Get2DCameraRatio: the smaller of the two ratios.
- `Camera2D.setFocus(x: number, y: number)` - Set2DCameraFocusX and Set2DCameraFocusY at once.
- `Camera2D.setFocusX(x: number)` - Set2DCameraFocusX
- `Camera2D.setFocusY(y: number)` - Set2DCameraFocusY
- `Camera2D.setAngleZ(degrees: number)` - Set2DCameraAngleZ: degrees.
- `Camera2D.setRatio(ratio: number)` - Set2DCameraRatio: both ratios at once (2 shows the frame twice as big).
- `Camera2D.setRatioX(ratioX: number)` - Set2DCameraRatioX: the scale across.
- `Camera2D.setRatioY(ratioY: number)` - Set2DCameraRatioY: the scale down.
- `Camera2D.reset()` - Reset2DCamera: back in the middle, not turned, at ratio 1.
- `Camera2D.getMatrix(): { number }` - The matrix the camera makes now: 16 numbers in the layout of @std/math/matrix (a point of the frame times it is where it is drawn).
